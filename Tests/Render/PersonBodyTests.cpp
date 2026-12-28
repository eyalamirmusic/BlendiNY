#include "Common.h"

#include <blendiny/Render/PersonBody.h>
#include <blendiny/Render/PersonHem.h>
#include <blendiny/Render/PersonInstance.h>

#include <algorithm>
#include <cmath>
#include <map>

using namespace nano;

namespace PersonBodyTests
{
using namespace blendiny::Render;
using namespace blendiny::Pedestrians;

namespace
{
constexpr auto fewMetresAway = Vec3 {0.f, 1.6f, -5.f};

PedestrianAppearance somebody(std::uint32_t id)
{
    auto person = PedestrianAppearance {};
    person.id = id;
    person.gait = 0.3f;
    person.pace = 1.4f;
    return person;
}

Vec3 placedBy(const PersonBone& bone, const Vec3& point)
{
    auto along = [&](const eacp::Maths::Vec4& row)
    { return row.x * point.x + row.y * point.y + row.z * point.z + row.w; };

    return {along(bone.x), along(bone.y), along(bone.z)};
}
} // namespace

auto tBodySize = test("PersonBody/standsOnTheGroundWithFewVertices") = []
{
    for (auto index = 0; index < numPersonBodies; ++index)
    {
        const auto kind = PersonBodyKind::at(index);
        const auto body = makePersonBody(kind);
        auto bounds = Bounds {};

        for (const auto& vertex: body.vertices)
            bounds.include(vertex.position);

        check(kind.index() == index);
        check(body.vertices.size() <= 1500);
        check(bounds.minimum.y == 0.f);
        check(std::abs(bounds.maximum.y - 1.791f) < 0.005f);
    }
};

auto tBodyFar = test("PersonBody/isMuchSimplerFarAway") = []
{
    for (auto index = 0; index < numOutfits; ++index)
    {
        const auto close = makePersonBody({(Outfit) index, PersonDetail::Close});
        const auto far = makePersonBody({(Outfit) index, PersonDetail::Far});
        check(5 * far.indices.size() < 2 * close.indices.size());
    }
};

auto tBodySkin = test("PersonBody/everyVertexFollowsBonesAndHasAColour") = []
{
    for (auto index = 0; index < numPersonBodies; ++index)
        for (const auto& vertex: makePersonBody(PersonBodyKind::at(index)).vertices)
        {
            const auto& skin = vertex.skin.values;
            check(skin[PersonSkin::firstBone] < numBones);
            check(skin[PersonSkin::secondBone] < numBones);
            check(skin[PersonSkin::part] < numPersonParts);
        }
};

void checkClosedAndFacingOutwards(const PersonBody& body)
{
    auto edges = std::map<std::pair<std::uint32_t, std::uint32_t>, int> {};
    auto volume = 0.f;

    for (auto first = 0; first < body.indices.size(); first += 3)
    {
        const std::uint32_t corners[] = {
            body.indices[first], body.indices[first + 1], body.indices[first + 2]};
        const auto& a = body.vertices[(int) corners[0]];
        const auto& b = body.vertices[(int) corners[1]];
        const auto& c = body.vertices[(int) corners[2]];
        const auto facing = cross(b.position - a.position, c.position - a.position);
        volume += dot(facing, a.position) / 6.f;

        // The rim of a slanted end belongs to the sides.
        check(std::max({dot(facing, unpackedNormal(a.normal)),
                        dot(facing, unpackedNormal(b.normal)),
                        dot(facing, unpackedNormal(c.normal))})
              > 0.f);

        for (auto corner = 0; corner < 3; ++corner)
            ++edges[{corners[corner], corners[(corner + 1) % 3]}];
    }

    check(volume > 0.03f);

    for (const auto& [edge, count]: edges)
    {
        check(count == 1);
        check(edges.contains({edge.second, edge.first}));
    }

    const auto crown = std::ranges::max_element(
        body.vertices, {}, [](const PersonVertex& v) { return v.position.y; });
    check(unpackedNormal(crown->normal).y > 0.99f);
}

auto tBodyClosed = test("PersonBody/isClosedAndFacesOutwards") = []
{
    for (auto index = 0; index < numPersonBodies; ++index)
        checkClosedAndFacingOutwards(makePersonBody(PersonBodyKind::at(index)));
};

struct PosedBody
{
    PosedBody(const PersonBody& body, const PackedPeople& packed)
    {
        for (const auto& vertex: body.vertices)
        {
            const auto& skin = vertex.skin.values;
            const auto share = (float) skin[PersonSkin::secondShare]
                               / (float) PersonSkin::wholeShare;
            const auto first =
                placedBy(packed.bones[skin[PersonSkin::firstBone]], vertex.position);
            const auto second = placedBy(packed.bones[skin[PersonSkin::secondBone]],
                                         vertex.position);
            points.add(first * (1.f - share) + second * share);
        }
    }

    eacp::Vector<Vec3> points;
};

bool isOnHem(const PersonVertex& vertex)
{
    return vertex.skin.values[PersonSkin::firstBone] == (int) frontOfHem;
}

bool isOnThigh(const PersonVertex& vertex)
{
    const auto bone = (Bone) vertex.skin.values[PersonSkin::firstBone];
    return bone == Bone::RightThigh || bone == Bone::LeftThigh;
}

// How often the line ahead of the point goes through the cloth of the hem.
int crossingsAhead(const Vec3& point, const PersonBody& body, const PosedBody& posed)
{
    auto crossings = 0;

    for (auto index = 0; index < body.indices.size(); index += 3)
    {
        if (!isOnHem(body.vertices[(int) body.indices[index]])
            && !isOnHem(body.vertices[(int) body.indices[index + 1]])
            && !isOnHem(body.vertices[(int) body.indices[index + 2]]))
            continue;

        const auto a = posed.points[(int) body.indices[index]] - point;
        const auto b = posed.points[(int) body.indices[index + 1]] - point;
        const auto c = posed.points[(int) body.indices[index + 2]] - point;
        const auto ofC = a.x * b.y - a.y * b.x;
        const auto ofA = b.x * c.y - b.y * c.x;
        const auto ofB = c.x * a.y - c.y * a.x;
        const auto isInside = (ofA > 0.f && ofB > 0.f && ofC > 0.f)
                              || (ofA < 0.f && ofB < 0.f && ofC < 0.f);

        if (isInside
            && (ofA * a.z + ofB * b.z + ofC * c.z) / (ofA + ofB + ofC) > 0.f)
            ++crossings;
    }

    return crossings;
}

auto tHemCovers = test("PersonHem/noLegComesThroughTheClothInAnyStep") = []
{
    constexpr auto numMoments = 16;
    constexpr auto peoplePerOutfit = 4;

    for (auto outfit: {Outfit::LongCoat, Outfit::JacketAndSkirt})
    {
        const auto body = makePersonBody({outfit, PersonDetail::Close});
        auto found = 0;
        auto covered = 0;

        for (auto id = 1u; found < peoplePerOutfit; ++id)
        {
            auto person = somebody(id * 2654435761u);
            const auto shape = PersonShape::from(person.id);

            if (shape.outfit != outfit)
                continue;

            ++found;

            for (auto moment = 0; moment < numMoments; ++moment)
            {
                person.gait = (float) moment / (float) numMoments;
                auto packed = PackedPeople {};
                packed.add(person, fewMetresAway);
                const auto posed = PosedBody {body, packed};
                auto lowestOfHem = 10.f;
                auto highestOfHem = 0.f;

                for (auto index = 0; index < body.vertices.size(); ++index)
                    if (isOnHem(body.vertices[index]))
                    {
                        lowestOfHem = std::min(lowestOfHem, posed.points[index].y);
                        highestOfHem = std::max(highestOfHem, posed.points[index].y);
                    }

                for (auto index = 0; index < body.vertices.size(); ++index)
                {
                    const auto& point = posed.points[index];

                    if (!isOnThigh(body.vertices[index])
                        || point.y < lowestOfHem + 0.03f
                        || point.y > highestOfHem - 0.03f)
                        continue;

                    ++covered;
                    check(crossingsAhead(point, body, posed) % 2 == 1);
                }
            }
        }

        check(covered > 500);
    }
};

auto tPackBags = test("PackedPeople/onlyCarriedBagsAreShown") = []
{
    auto numWith = 0;
    auto numWithout = 0;

    for (auto id = 1u; id <= 200u; ++id)
    {
        const auto person = somebody(id * 2654435761u);
        const auto shape = PersonShape::from(person.id);

        if (shape.outfit != Outfit::Suit)
            continue;

        auto packed = PackedPeople {};
        packed.add(person, fewMetresAway);
        const auto& bag = packed.bones[(int) Bone::RightBag];
        const auto isShown = bag.y.y != 0.f;
        check(isShown == (shape.bagHand == BagHand::Right));
        ++(isShown ? numWith : numWithout);
    }

    check(numWith > 0 && numWithout > 0);
};

auto tPackFar = test("PackedPeople/farPeopleHaveTheSimplerBody") = []
{
    auto detailAt = [](float distance)
    {
        auto packed = PackedPeople {};
        auto person = somebody(9);
        person.position = {0.f, distance};
        packed.add(person, {});
        check(packed.bodies[0].outfit == PersonShape::from(person.id).outfit);
        return packed.bodies[0].detail;
    };

    check(detailAt(personFarStart - 0.1f) == PersonDetail::Close);
    check(detailAt(personFarStart + 0.1f) == PersonDetail::Far);
};

auto tPackBones = test("PackedPeople/bonesTakeTheBodyToThePose") = []
{
    for (auto id = 1u; id <= 40u; ++id)
    {
        auto packed = PackedPeople {};
        const auto person = somebody(id * 2654435761u);
        packed.add(person, fewMetresAway);

        const auto shape = PersonShape::from(person.id);
        const auto pose = PersonPose::of(shape, WalkState::of(person));

        for (auto index = 0; index < numBones; ++index)
        {
            const auto bone = (Bone) index;

            if (bone == Bone::RightBag || bone == Bone::LeftBag)
                continue;

            const auto pivot = restPivotOf(bone, shape.outfit);
            const auto expected = eacp::Maths::transformPoint(pose[bone], pivot);
            check(length(placedBy(packed.bones[index], pivot) - expected) < 1e-5f);
        }
    }
};

auto tPackOrder = test("PackedPeople/everyoneKeepsTheirOwnPlaceBonesAndColours") = []
{
    auto packed = PackedPeople {};
    constexpr auto numPeople = 5;

    for (auto index = 0; index < numPeople; ++index)
    {
        auto person = somebody((std::uint32_t) index * 77u + 3u);
        person.position = {(float) index, 2.f * (float) index};
        person.height = 0.5f * (float) index;
        person.heading = 0.1f * (float) index;
        packed.add(person, fewMetresAway);
    }

    check(packed.size() == numPeople);
    check(packed.bones.size() == numPeople * numBones);
    check(packed.colours.size() == numPeople * numPersonParts);

    for (auto index = 0; index < numPeople; ++index)
    {
        const auto& instance = packed.instances[index];
        const auto step = (float) index;
        check(instance.number == step);
        check(instance.position == Vec3 {step, 0.5f * step, 2.f * step});
        check(instance.heading == 0.1f * step);
        check(instance.shownShare == 1.f);

        const auto shape =
            PersonShape::from(somebody((std::uint32_t) index * 77u + 3u).id);

        for (auto part = 0; part < numPersonParts; ++part)
        {
            const auto& colour = packed.colours[index * numPersonParts + part];
            const auto root = (float) colour.values[0] / 255.f;
            const auto red = shape.colours[(PersonPart) part].x;
            check(std::abs(root * root - red) < 0.005f);
        }
    }

    packed.clear();
    check(packed.size() == 0 && packed.bones.empty() && packed.colours.empty());
};

auto tPackFade = test("PackedPeople/fadeWithTheirDistanceAndOwnOpacity") = []
{
    auto shareAt = [](float distance, float opacity)
    {
        auto packed = PackedPeople {};
        auto person = somebody(9);
        person.position = {0.f, distance};
        person.opacity = opacity;
        packed.add(person, {});
        return packed.size() == 0 ? 0.f : packed.instances[0].shownShare;
    };

    constexpr auto halfway = 0.5f * (personFadeStart + personFadeEnd);
    check(shareAt(3.f, 1.f) == 1.f);
    check(shareAt(personFadeStart, 1.f) == 1.f);
    check(std::abs(shareAt(halfway, 1.f) - 0.5f) < 1e-4f);
    check(std::abs(shareAt(halfway, 0.5f) - 0.25f) < 1e-4f);
    check(shareAt(3.f, 0.4f) == 0.4f);
    check(shareAt(3.f, 0.f) == 0.f);

    constexpr auto nearHalfway = 0.5f * (personNearFadeStart + personNearFadeEnd);
    check(shareAt(personNearFadeStart, 1.f) == 1.f);
    check(std::abs(shareAt(nearHalfway, 1.f) - 0.5f) < 1e-4f);
    check(shareAt(personNearFadeEnd, 1.f) == 0.f);
    check(shareAt(personFadeEnd, 1.f) == 0.f);
    check(shareAt(1000.f, 1.f) == 0.f);
};
} // namespace PersonBodyTests
