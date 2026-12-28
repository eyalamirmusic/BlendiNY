#include "Parapets.h"

#include "Rings.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace blendiny::Shapes
{
namespace
{
// The sizes are from city/roofs.js in Blendi's Manhattan, MIT License, Copyright
// (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto shortestParapet = 0.3;
constexpr auto samePointDistance = 0.025;

struct Interval
{
    double from = 0.0;
    double to = 0.0;
};

struct RoofEdge
{
    RoofEdge(World::PointXZ fromToUse, World::PointXZ toToUse)
        : from(fromToUse)
        , to(toToUse)
    {
        auto x = (double) to.x - from.x;
        auto z = (double) to.z - from.z;
        length = std::hypot(x, z);
        axis = {x / length, z / length};
    }

    // x runs along the edge and z into the roof.
    RoofPoint toEdge(World::PointXZ point) const
    {
        auto x = (double) point.x - from.x;
        auto z = (double) point.z - from.z;
        return {x * axis.x + z * axis.z, x * axis.z - z * axis.x};
    }

    World::PointXZ toWorld(double along, double inwards) const
    {
        return {(float) (from.x + along * axis.x + inwards * axis.z),
                (float) (from.z + along * axis.z - inwards * axis.x)};
    }

    World::PointXZ from;
    World::PointXZ to;
    RoofPoint axis;
    double length = 0.0;
};

using RoofEdges = eacp::Vector<RoofEdge>;

RoofEdges edgesOf(const World::Ring& ring)
{
    auto points = World::Ring {};

    auto isFarFrom = [](World::PointXZ a, World::PointXZ b)
    {
        return std::hypot((double) a.x - b.x, (double) a.z - b.z)
               > samePointDistance;
    };

    for (auto point: ring)
        if (points.empty() || isFarFrom(point, points.back()))
            points.add(point);

    while (points.size() > 1 && !isFarFrom(points.back(), points[0]))
        points.pop_back();

    auto edges = RoofEdges {};

    if (points.size() < 3)
        return edges;

    for (auto index = 0; index < points.size(); ++index)
        edges.emplace_back(points[index], points[(index + 1) % points.size()]);

    return edges;
}

bool isWithin(const Prism& prism, World::PointXZ point)
{
    auto holdsPoint = [&](const World::Ring& ring) { return isInside(ring, point); };

    return holdsPoint(prism.outline)
           && std::ranges::none_of(prism.holes, holdsPoint);
}

// Where the line between two points passes through the parapet's strip.
std::optional<Interval> crossingOf(RoofPoint a, RoofPoint b)
{
    constexpr auto clearance = 0.02;
    constexpr auto stripStart = 0.005;
    constexpr auto stripEnd = ParapetSize::innerFace + 0.01;

    if (a.z > b.z)
        std::swap(a, b);

    if (b.z < stripStart || a.z > stripEnd)
        return {};

    auto alongAt = [&](double inwards)
    {
        if (b.z - a.z < 1e-9)
            return a.x;

        return a.x + (b.x - a.x) * (inwards - a.z) / (b.z - a.z);
    };

    auto from = a.z < stripStart ? alongAt(stripStart) : a.x;
    auto to = b.z > stripEnd ? alongAt(stripEnd) : b.x;
    return Interval {std::min(from, to) - clearance, std::max(from, to) + clearance};
}

struct ParapetCorner
{
    ParapetCorner(const RoofEdge& before, const RoofEdge& after)
    {
        auto [x, z] = before.axis;
        auto sine = after.axis.x * z - after.axis.z * x;
        auto cosine = after.axis.x * x + after.axis.z * z;
        halfTurnTangent = sine / std::max(1.0 + cosine, 1e-6);
    }

    // How far from the corner both parapets start, so that no gap is left
    // between them. Negative where the roof turns inwards.
    double inset() const
    {
        constexpr auto longestInset = 0.15;
        constexpr auto longestOvershoot = 0.35;

        return halfTurnTangent > 0.0
                   ? std::min(halfTurnTangent * ParapetSize::outerFace, longestInset)
                   : std::max(halfTurnTangent * ParapetSize::innerFace,
                              -longestOvershoot);
    }

    bool hidesEnds() const { return std::abs(halfTurnTangent) < 1.1; }

    double halfTurnTangent = 0.0;
};

struct Piece
{
    Interval along;
    bool startsAtCorner = false;
    bool endsAtCorner = false;
};

struct ParapetFinder
{
    ParapetFinder(const Prism& roofToUse,
                  const eacp::Vector<const Prism*>& tallerToUse)
        : roof(roofToUse)
        , taller(tallerToUse)
    {
        addRings(roof, rings);

        for (auto* prism: taller)
            addRings(*prism, tallerRings);
    }

    static void addRings(const Prism& prism, eacp::Vector<RoofEdges>& rings)
    {
        rings.add(edgesOf(prism.outline));

        for (auto& hole: prism.holes)
            rings.add(edgesOf(hole));
    }

    eacp::Vector<Interval> crossingsOf(const RoofEdge& edge) const
    {
        auto crossings = eacp::Vector<Interval> {};

        for (auto* group: {&rings, &tallerRings})
            for (auto& ring: *group)
                for (auto& other: ring)
                    if (&other != &edge)
                        if (auto crossing = crossingOf(edge.toEdge(other.from),
                                                       edge.toEdge(other.to)))
                            crossings.add(*crossing);

        std::ranges::sort(crossings, {}, &Interval::from);
        return crossings;
    }

    bool isOnOpenRoof(World::PointXZ point) const
    {
        auto coversPoint = [&](const Prism* prism)
        { return isWithin(*prism, point); };

        return isWithin(roof, point) && std::ranges::none_of(taller, coversPoint);
    }

    eacp::Vector<Piece> piecesOf(const RoofEdge& edge, Interval whole) const
    {
        constexpr auto middleOfParapet =
            (ParapetSize::outerFace + ParapetSize::innerFace) * 0.5;

        auto pieces = eacp::Vector<Piece> {};
        auto start = whole.from;

        auto addUpTo = [&](double end)
        {
            auto middle = edge.toWorld((start + end) * 0.5, middleOfParapet);

            if (end - start >= shortestParapet && isOnOpenRoof(middle))
                pieces.add({{start, end}, start == whole.from, end == whole.to});
        };

        for (auto& crossing: crossingsOf(edge))
        {
            if (crossing.from >= whole.to)
                break;

            if (crossing.to <= start)
                continue;

            addUpTo(crossing.from);
            start = crossing.to;
        }

        addUpTo(whole.to);
        return pieces;
    }

    void addRing(const RoofEdges& ring)
    {
        auto numEdges = ring.size();
        auto corners = eacp::Vector<ParapetCorner> {};
        auto pieces = eacp::Vector<eacp::Vector<Piece>> {};

        for (auto index = 0; index < numEdges; ++index)
            corners.emplace_back(ring[(index + numEdges - 1) % numEdges],
                                 ring[index]);

        for (auto index = 0; index < numEdges; ++index)
        {
            auto& edge = ring[index];
            auto whole =
                Interval {corners[index].inset(),
                          edge.length - corners[(index + 1) % numEdges].inset()};

            pieces.add(edge.length > ParapetSize::shortestEdge
                           ? piecesOf(edge, whole)
                           : eacp::Vector<Piece> {});
        }

        for (auto index = 0; index < numEdges; ++index)
        {
            auto nextIndex = (index + 1) % numEdges;
            auto& before = pieces[(index + numEdges - 1) % numEdges];
            auto& after = pieces[nextIndex];

            auto canJoinBefore = corners[index].hidesEnds() && !before.empty()
                                 && before.back().endsAtCorner;
            auto canJoinAfter = corners[nextIndex].hidesEnds() && !after.empty()
                                && after[0].startsAtCorner;

            for (auto& piece: pieces[index])
                addParapet(ring[index],
                           piece,
                           piece.startsAtCorner && canJoinBefore,
                           piece.endsAtCorner && canJoinAfter);
        }
    }

    void addParapet(const RoofEdge& edge,
                    const Piece& piece,
                    bool isFromJoined,
                    bool isToJoined)
    {
        auto [from, to] = piece.along;

        parapets.add({.outerFrom = edge.toWorld(from, ParapetSize::outerFace),
                      .outerTo = edge.toWorld(to, ParapetSize::outerFace),
                      .innerFrom = edge.toWorld(from, ParapetSize::innerFace),
                      .innerTo = edge.toWorld(to, ParapetSize::innerFace),
                      .isFromJoined = isFromJoined,
                      .isToJoined = isToJoined});
    }

    const Prism& roof;
    const eacp::Vector<const Prism*>& taller;

    eacp::Vector<RoofEdges> rings;
    eacp::Vector<RoofEdges> tallerRings;
    eacp::Vector<Parapet> parapets;
};
} // namespace

float parapetHeightOf(int wallType)
{
    constexpr auto tenement = 2;
    constexpr auto curtainWall = 7;

    if (wallType == tenement)
        return 0.368f;

    return wallType == curtainWall ? 0.861f : 0.537f;
}

eacp::Vector<Parapet> parapetsOf(const Prism& roof,
                                 const eacp::Vector<const Prism*>& taller)
{
    auto finder = ParapetFinder {roof, taller};

    for (auto& ring: finder.rings)
        finder.addRing(ring);

    return std::move(finder.parapets);
}
} // namespace blendiny::Shapes
