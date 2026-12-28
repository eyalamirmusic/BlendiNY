#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Landmarks/SignLetters.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Movement/Footprints.h>
#include <blendiny/Shapes/Rings.h>
#include <blendiny/World/TileArchive.h>

#include <EACPModels/Maths/Bounds.h>

#include <eacp/Core/Maths/Constants.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <utility>

namespace RadioCityTests
{
using namespace nano;
using namespace blendiny;
using Shapes::RoofDetailMesh;
using Shapes::Vec3;
using World::PointXZ;

constexpr auto hallBin = 1083862;
constexpr auto towerBin = 1083861;
constexpr auto radioCityTile = World::TileKey {-5, -29};

constexpr auto touching = 0.02f;

const Landmarks::Landmark& hall()
{
    return *Landmarks::findLandmark(hallBin);
}

const Landmarks::Landmark& signs()
{
    return *Landmarks::findLandmark(towerBin);
}

// One solid, in the landmark's own metres.
struct Part
{
    RoofDetailMesh mesh;
    EACPModels::Bounds bounds;
};

eacp::Vector<Part> partsOf(const Landmarks::Landmark& landmark)
{
    auto parts = eacp::Vector<Part> {};

    auto add = [&](const eacp::Vector<Landmarks::Solid>& solids,
                   const Landmarks::Frame& axis)
    {
        for (auto& solid: solids)
        {
            check(solid.copies == 1);
            auto& part = parts.create();
            Landmarks::addSolids(part.mesh, {solid}, axis);

            for (auto& vertex: part.mesh.vertices)
                part.bounds.include(vertex.position);
        }
    };

    add(landmark.solids, {landmark.solidsAxis});

    for (auto& group: landmark.solidGroups)
        for (auto& place: group.places)
            add(group.solids, place);

    return parts;
}

bool touches(const EACPModels::Bounds& a, const EACPModels::Bounds& b)
{
    for (auto axis = 0; axis < 3; ++axis)
        if (a.minimum[axis] > b.maximum[axis] + touching
            || b.minimum[axis] > a.maximum[axis] + touching)
            return false;

    return true;
}

bool hasEveryEdgeTwice(const RoofDetailMesh& mesh)
{
    using Position = std::array<float, 3>;
    auto edges = std::map<std::pair<Position, Position>, int> {};

    auto positionAt = [&](int index)
    {
        auto& position = mesh.vertices[(int) mesh.indices[index]].position;
        return Position {position.x, position.y, position.z};
    };

    for (auto index = 0; index < mesh.indices.size(); ++index)
    {
        auto next = index % 3 == 2 ? index - 2 : index + 1;
        ++edges[{positionAt(index), positionAt(next)}];
        --edges[{positionAt(next), positionAt(index)}];
    }

    return !edges.empty()
           && std::ranges::all_of(edges,
                                  [](auto& edge) { return edge.second == 0; });
}

double volumeOf(const Part& part)
{
    auto middle = part.bounds.centre();
    auto volume = 0.0;

    auto cornerOf = [&](int index)
    { return part.mesh.vertices[(int) part.mesh.indices[index]].position - middle; };

    for (auto first = 0; first < part.mesh.indices.size(); first += 3)
        volume +=
            dot(cornerOf(first), cross(cornerOf(first + 1), cornerOf(first + 2)))
            / 6.0;

    return volume;
}

const World::Tile& tile()
{
    static const auto shared = World::TileArchive::embedded().load(radioCityTile);
    return shared;
}

auto tClosed = test("RadioCity/everythingIsClosedAndFacesOutwards") = []
{
    auto numTriangles = 0;

    for (auto* landmark: {&hall(), &signs()})
        for (auto& part: partsOf(*landmark))
        {
            check(hasEveryEdgeTwice(part.mesh));
            check(volumeOf(part) > 0.0);
            numTriangles += part.mesh.indices.size() / 3;
        }

    std::printf("Radio City has %d triangles of solids\n", numTriangles);
    check(numTriangles > 4000);
    check(numTriangles < 16000);
};

// From the walls outwards, each part has to touch one that is held already.
auto tHeld = test("RadioCity/noPartIsLooseInTheAir") = []
{
    constexpr auto lowestAvenueRoof = 24.2f;

    auto inTheHall = EACPModels::Bounds {};
    auto& hallTiers = hall().tiers;

    for (auto [x, z]: hallTiers.front().outline)
        for (auto height: {0.f, hallTiers.back().top})
            inTheHall.include(Vec3 {x, height, z});

    auto inTheTower = EACPModels::Bounds {};
    inTheTower.include(Vec3 {0.f, 0.f, -60.f});
    inTheTower.include(Vec3 {108.f, lowestAvenueRoof, 0.f});

    for (auto& [landmark, walls]:
         {std::pair {&hall(), inTheHall}, std::pair {&signs(), inTheTower}})
    {
        auto loose = partsOf(*landmark);
        auto held = eacp::Vector<EACPModels::Bounds> {walls};

        for (auto next = 0; next < held.size(); ++next)
        {
            auto holder = held[next];

            for (auto& part: loose)
                if (touches(part.bounds, holder))
                    held.add(part.bounds);

            loose.eraseIf([&](const Part& part)
                          { return touches(part.bounds, holder); });
        }

        check(loose.empty());
    }
};

auto tClearance = test("RadioCity/peopleWalkUnderTheMarquee") = []
{
    constexpr auto lowest = 3.6f;
    auto furthestOverTheAvenue = 0.f;

    for (auto& part: partsOf(signs()))
    {
        check(part.bounds.minimum.y > lowest);
        furthestOverTheAvenue =
            std::min(furthestOverTheAvenue, part.bounds.minimum.x);
    }

    check(furthestOverTheAvenue < -3.5f);
    check(furthestOverTheAvenue > -3.8f);
    check(signs().streetWalls.empty());

    auto walls = tile();
    Landmarks::openStreetLevel(walls.buildings);
    check(walls.buildings.size() == tile().buildings.size());
    auto footprints = Movement::Footprints {{&walls, 1}};

    auto isStopped = [&](PointXZ local)
    { return footprints.contains(signs().frame.toWorld(local)); };

    for (auto along: {1.f, 7.f, 20.f, 40.f, 57.f, 100.f})
    {
        check(!isStopped({along, 0.6f}));
        check(!isStopped({along, 3.f}));
        check(isStopped({along, -0.5f}));
    }

    for (auto along: {-1.f, -9.f, -17.f})
    {
        check(!isStopped({-0.6f, along}));
        check(isStopped({0.5f, along}));
    }
};

auto tBlades = test("RadioCity/theBladesRiseFromTheMarquee") = []
{
    auto numBlades = 0;

    for (auto& part: partsOf(signs()))
    {
        auto& [low, high] = part.bounds;

        if (high.y - low.y < 27.f || high.x - low.x < 3.f)
            continue;

        ++numBlades;
        check(std::abs(high.y - 34.7f) < 0.01f);
        check(low.y < 7.02f && low.y > 6.f);
        check(high.x > -0.01f);
        check(low.x > -3.6f);
        check(low.z > -18.f && high.z < 0.f);
    }

    check(numBlades == 2);
};

auto tSurvey = test("RadioCity/theHallFillsItsSurveyedOutline") = []
{
    auto building =
        std::ranges::find(tile().buildings, hallBin, &World::Building::bin);
    check(building != tile().buildings.end());

    if (building == tile().buildings.end())
        return;

    for (auto corner: hall().tiers.front().outline)
    {
        auto drawn = hall().frame.toWorld(corner);
        check(std::ranges::any_of(
            building->outline,
            [&](PointXZ surveyed)
            {
                return std::hypot(surveyed.x - drawn.x, surveyed.z - drawn.z) < 0.1f;
            }));
    }

    check(std::abs(hall().tiers.back().top - building->height) < 0.1f);

    for (auto& tier: hall().tiers)
        check(Shapes::twiceSignedArea(tier.outline) < 0.0);
};

auto tLetters = test("SignLetters/fillTheirLine") = []
{
    constexpr auto lineMiddle = Vec3 {3.f, 10.f, 2.f};

    auto boundsOf = [&](std::string_view text)
    {
        auto solids = eacp::Vector<Landmarks::Solid> {};
        Landmarks::addSignText(solids,
                               {.text = text,
                                .middle = lineMiddle,
                                .pitch = 2.f,
                                .height = 3.f,
                                .stroke = 0.3f,
                                .depth = 0.2f,
                                .colour = {200, 40, 30}});

        auto mesh = RoofDetailMesh {};
        Landmarks::addSolids(mesh, solids, Landmarks::Frame {});
        auto bounds = EACPModels::Bounds {};

        for (auto& vertex: mesh.vertices)
            bounds.include(vertex.position);

        return bounds;
    };

    for (auto letter: std::string_view {"ACDHILMORSTUY"})
    {
        auto bounds = boundsOf({&letter, 1});
        check(std::abs(bounds.centre().x - lineMiddle.x) < 0.15f);
        check(bounds.maximum.x - bounds.minimum.x < 2.f);
        check(std::abs(bounds.minimum.y - 8.5f) < 0.3f);
        check(std::abs(bounds.maximum.y - 11.5f) < 0.3f);
        check(std::abs(bounds.minimum.z - 2.f) < 0.001f);
        check(std::abs(bounds.maximum.z - 2.2f) < 0.001f);
    }

    auto line = boundsOf("RADIO CITY");
    check(std::abs(line.centre().x - lineMiddle.x) < 0.2f);
    check(line.maximum.x - line.minimum.x > 17.f);
    check(line.maximum.x - line.minimum.x < 19.1f);
};
} // namespace RadioCityTests
