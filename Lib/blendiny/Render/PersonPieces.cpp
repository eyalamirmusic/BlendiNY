#include "PersonPieces.h"

#include "PersonHem.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blendiny::Render
{
using namespace Pedestrians;

namespace
{
constexpr auto fullTurn = 2.f * std::numbers::pi_v<float>;

Ring between(const Ring& a, const Ring& b, float height)
{
    const auto part = (height - a.height) / (b.height - a.height);

    return {.height = height,
            .halfWidth = std::lerp(a.halfWidth, b.halfWidth, part),
            .halfDepth = std::lerp(a.halfDepth, b.halfDepth, part),
            .ahead = std::lerp(a.ahead, b.ahead, part),
            .secondShare = std::lerp(a.secondShare, b.secondShare, part),
            .aside = std::lerp(a.aside, b.aside, part)};
}

float differenceOf(const Ring& a, const Ring& b)
{
    constexpr auto metresPerShare = 0.04f;

    return std::max({std::abs(a.halfWidth - b.halfWidth),
                     std::abs(a.halfDepth - b.halfDepth),
                     std::abs(a.ahead - b.ahead),
                     std::abs(a.aside - b.aside),
                     metresPerShare * std::abs(a.secondShare - b.secondShare)});
}

// Adds the needed rings between the first and the last, without those two.
void addNeededBetween(std::span<const Ring> rings, Rings& needed)
{
    constexpr auto tolerance = 0.014f;
    auto worst = std::size_t {0};
    auto largest = tolerance;

    for (auto index = std::size_t {1}; index + 1 < rings.size(); ++index)
    {
        const auto& ring = rings[index];
        const auto difference =
            differenceOf(ring, between(rings.front(), rings.back(), ring.height));

        if (difference > largest)
        {
            largest = difference;
            worst = index;
        }
    }

    if (worst == 0)
        return;

    addNeededBetween(rings.first(worst + 1), needed);
    needed.add(rings[worst]);
    addNeededBetween(rings.subspan(worst), needed);
}

Rings simplified(std::span<const Ring> rings)
{
    auto needed = Rings {};
    needed.add(rings.front());
    addNeededBetween(rings, needed);
    needed.add(rings.back());
    return needed;
}

int fewerSides(int sides)
{
    constexpr auto fewest = 4;
    return std::max(fewest, sides / 2);
}

// Of a polygon with its corners on a circle, against the circle.
float areaShare(int sides)
{
    const auto angle = fullTurn / (float) sides;
    return std::sin(angle) / angle;
}

float withCorners(float unit, float roundness)
{
    return std::copysign(std::pow(std::abs(unit), roundness), unit);
}

// From the front towards the body's left.
Vec3 towards(const Ring& ring, int side, const Piece& piece)
{
    const auto angle = fullTurn * (float) side / (float) piece.sides;
    return {ring.halfWidth * withCorners(std::sin(angle), piece.roundness),
            0.f,
            ring.halfDepth * withCorners(std::cos(angle), piece.roundness)};
}

// Follows the front of a hem all the way round to the outsides of the legs.
float backShareOf(const Ring& ring, const Vec3& offset)
{
    return std::clamp(0.5f - offset.z / ring.halfDepth, 0.f, 1.f);
}

PersonVertex skinned(Bones bones, float secondShare, PersonPart part)
{
    const auto share = std::lround(secondShare * PersonSkin::wholeShare);

    return {.position = {},
            .normal = {},
            .skin = {{(std::uint8_t) bones.first,
                      (std::uint8_t) bones.second,
                      (std::uint8_t) share,
                      (std::uint8_t) part}}};
}
} // namespace

Ring ringAt(std::span<const Ring> rings, float height)
{
    for (auto index = std::size_t {1}; index < rings.size(); ++index)
        if (height <= rings[index].height)
            return between(rings[index - 1], rings[index], height);

    return rings.back();
}

PersonPieces::PersonPieces(PersonDetail detailToUse)
    : detail(detailToUse)
{
}

void PersonPieces::add(const Piece& piece, std::span<const Ring> rings)
{
    if (detail == PersonDetail::Close)
    {
        addRings(piece, rings);
        return;
    }

    auto simpler = piece;
    simpler.sides = fewerSides(piece.sides);
    const auto wider = std::sqrt(areaShare(piece.sides) / areaShare(simpler.sides));
    auto fewer = simplified(rings);

    for (auto& ring: fewer)
    {
        ring.halfWidth *= wider;
        ring.halfDepth *= wider;
    }

    addRings(simpler, {fewer.data(), (std::size_t) fewer.size()});
}

void PersonPieces::addRings(const Piece& piece, std::span<const Ring> rings)
{
    const auto firstVertex = body.vertices.size();
    const auto lowest = rings.front().height;
    const auto rise = rings.back().height - lowest;

    auto placed = [&](Ring ring)
    {
        const auto part = (ring.height - lowest) / rise;
        ring.aside += std::lerp(piece.sideAtFirst, piece.sideAtLast, part);
        return ring;
    };

    const auto bottom = addVertex(piece, placed(rings.front()), {});
    const auto top = addVertex(piece, placed(rings.back()), {});
    const auto numRings = (int) rings.size();

    for (const auto& ring: rings)
        for (auto side = 0; side < piece.sides; ++side)
            addVertex(piece, placed(ring), towards(ring, side, piece));

    auto vertexOf = [&](int ring, int side)
    {
        return (std::uint32_t) (firstVertex + 2 + ring * piece.sides
                                + side % piece.sides);
    };

    for (auto side = 0; side < piece.sides; ++side)
    {
        addEnd(bottom, vertexOf(0, side + 1), vertexOf(0, side));
        addEnd(top, vertexOf(numRings - 1, side), vertexOf(numRings - 1, side + 1));

        for (auto ring = 0; ring + 1 < numRings; ++ring)
        {
            const auto a = vertexOf(ring, side);
            const auto b = vertexOf(ring, side + 1);
            const auto c = vertexOf(ring + 1, side + 1);
            const auto d = vertexOf(ring + 1, side);
            addTriangle(a, b, c);
            addTriangle(a, c, d);
        }
    }
}

std::uint32_t
    PersonPieces::addVertex(const Piece& piece, const Ring& ring, const Vec3& offset)
{
    const auto isInHem = piece.hasHem && ring.height <= hemTop;
    auto vertex =
        isInHem
            ? skinned({frontOfHem, backOfHem}, backShareOf(ring, offset), piece.part)
            : skinned(piece.bones, ring.secondShare, piece.part);

    vertex.position = Vec3 {ring.aside, ring.height, ring.ahead} + offset;
    body.vertices.add(vertex);
    normals.add(Vec3 {});
    return (std::uint32_t) (body.vertices.size() - 1);
}

void PersonPieces::addTriangle(std::uint32_t a, std::uint32_t b, std::uint32_t c)
{
    const auto facing = addIndices(a, b, c);

    for (auto index: {a, b, c})
        normals[(int) index] = normals[(int) index] + facing;
}

void PersonPieces::addEnd(std::uint32_t middle, std::uint32_t b, std::uint32_t c)
{
    const auto facing = addIndices(middle, b, c);
    normals[(int) middle] = normals[(int) middle] + facing;
}

Vec3 PersonPieces::addIndices(std::uint32_t a, std::uint32_t b, std::uint32_t c)
{
    for (auto index: {a, b, c})
        body.indices.add(index);

    const auto& origin = body.vertices[(int) a].position;
    return cross(body.vertices[(int) b].position - origin,
                 body.vertices[(int) c].position - origin);
}

PersonBody PersonPieces::build() const
{
    auto built = body;

    for (auto index = 0; index < built.vertices.size(); ++index)
        built.vertices[index].normal = packedNormal(normalize(normals[index]));

    return built;
}
} // namespace blendiny::Render
