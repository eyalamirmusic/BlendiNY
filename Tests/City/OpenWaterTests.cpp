#include <blendiny/Movement/GroundLevels.h>
#include <blendiny/Shapes/Rings.h>
#include <blendiny/Shapes/RoadMarkingMesh.h>
#include <blendiny/Shapes/TunnelRoads.h>
#include <blendiny/World/CityPlan.h>
#include <blendiny/World/FarLand.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>

namespace OpenWaterTests
{
using namespace nano;
using namespace blendiny;
using World::PointXZ;
using World::RoadClass;
using World::Surface;
using World::Tile;
using World::TileKey;

using Tiles = eacp::Vector<Tile>;
using Names = std::set<std::string>;

TileKey tileAt(PointXZ point)
{
    auto indexAt = [](float position)
    { return (int) std::floor(position / TileKey::sizeInMetres); };

    return {indexAt(point.x), indexAt(point.z)};
}

// What may touch each tile, so that a query need not search the whole city.
template <typename Shape>
struct ShapesByTile
{
    void add(const Shape& shape, const World::Ring& corners, float margin)
    {
        auto [left, right] = std::ranges::minmax(corners, {}, &PointXZ::x);
        auto [top, bottom] = std::ranges::minmax(corners, {}, &PointXZ::z);
        auto first = tileAt({left.x - margin, top.z - margin});
        auto last = tileAt({right.x + margin, bottom.z + margin});

        for (auto i = first.i; i <= last.i; ++i)
            for (auto j = first.j; j <= last.j; ++j)
                shapes[{i, j}].add(shape);
    }

    const eacp::Vector<Shape>& around(PointXZ point) const
    {
        static const auto none = eacp::Vector<Shape> {};
        auto found = shapes.find(tileAt(point));
        return found == shapes.end() ? none : found->second;
    }

    std::map<TileKey, eacp::Vector<Shape>> shapes;
};

struct Water
{
    Water()
    {
        auto far = World::FarLand::embedded();

        for (auto first = 0; first < far.triangleIndices.size(); first += 3)
        {
            auto corners = World::Ring {};

            for (auto corner = first; corner < first + 3; ++corner)
                corners.add(far.points[(int) far.triangleIndices[corner]].position);

            if (Shapes::twiceSignedArea(corners) != 0.0)
                farLand.add(corners, corners, 0.f);
        }

        for (auto& ring: shoreline)
            for (auto index = 0; index < ring.size(); ++index)
            {
                auto edge =
                    World::Ring {ring[index], ring[(index + 1) % ring.size()]};
                coast.add(edge, edge, 1.f);
            }
    }

    bool isAt(PointXZ point) const
    {
        return !isInsideShoreline(point) && !isIn(farLand.around(point), point);
    }

    // A tile without a coast is the same all over, so one search is enough for it.
    bool isInsideShoreline(PointXZ point) const
    {
        if (!coast.around(point).empty())
            return isIn(shoreline, point);

        auto [found, isNew] = isLand.try_emplace(tileAt(point));

        if (isNew)
            found->second = isIn(shoreline, point);

        return found->second;
    }

    static bool isIn(const eacp::Vector<World::Ring>& rings, PointXZ point)
    {
        return std::ranges::any_of(rings,
                                   [&](const World::Ring& ring)
                                   { return Shapes::isInside(ring, point); });
    }

    eacp::Vector<World::Ring> shoreline = World::CityPlan::embedded().shoreline;
    ShapesByTile<World::Ring> farLand;
    ShapesByTile<World::Ring> coast;
    mutable std::map<TileKey, bool> isLand;
};

float distanceBetween(const World::StreetSegment& street, PointXZ point)
{
    auto alongX = street.end.x - street.start.x;
    auto alongZ = street.end.z - street.start.z;
    auto offsetX = point.x - street.start.x;
    auto offsetZ = point.z - street.start.z;
    auto squaredLength = std::max(alongX * alongX + alongZ * alongZ, 0.0001f);
    auto share =
        std::clamp((offsetX * alongX + offsetZ * alongZ) / squaredLength, 0.f, 1.f);

    return std::hypot(offsetX - alongX * share, offsetZ - alongZ * share);
}

struct Streets
{
    static constexpr auto reach = 20.f;

    explicit Streets(const Tiles& tiles)
    {
        for (auto& tile: tiles)
            for (auto& street: tile.streets)
                segments.add(street, {street.start, street.end}, reach);
    }

    // The class of the street that runs there.
    std::optional<RoadClass> nearestTo(PointXZ point) const
    {
        auto nearest = std::optional<RoadClass> {};
        auto distance = reach;

        for (auto& street: segments.around(point))
            if (auto found = distanceBetween(street, point); found < distance)
            {
                distance = found;
                nearest = street.roadClass;
            }

        return nearest;
    }

    ShapesByTile<World::StreetSegment> segments;
};

struct City
{
    City()
    {
        fixed = archived;
        auto tunnelRoads = Shapes::TunnelRoads {water.shoreline};

        for (auto& tile: fixed)
            tunnelRoads.add(tile);

        for (auto& tile: fixed)
            tunnelRoads.removeFrom(tile);
    }

    Water water;
    Tiles archived = World::TileArchive::embedded().loadAll();
    Tiles fixed;
    Streets streets {archived};
};

const City& city()
{
    static const auto shared = City {};
    return shared;
}

bool isPaved(const World::GroundLayer& layer)
{
    return layer.surface == (int) Surface::Asphalt
           || layer.surface == (int) Surface::Flags
           || layer.surface == (int) Surface::Stone;
}

// Visits points of the triangle in world space, at most about 4 m apart.
template <typename Visit>
void forEachPointIn(const World::GroundLayer& layer,
                    int firstIndex,
                    PointXZ origin,
                    const Visit& visit)
{
    constexpr auto step = 4.f;

    auto cornerAt = [&](int corner)
    { return layer.points[(int) layer.triangleIndices[firstIndex + corner]]; };

    auto a = cornerAt(0);
    auto b = cornerAt(1);
    auto c = cornerAt(2);
    auto longest = std::max({std::hypot(b.x - a.x, b.z - a.z),
                             std::hypot(c.x - b.x, c.z - b.z),
                             std::hypot(a.x - c.x, a.z - c.z)});
    auto numSteps = (int) (longest / step) + 1;

    for (auto i = 0; i < numSteps; ++i)
        for (auto j = 0; i + j < numSteps; ++j)
        {
            auto toB = ((float) i + 1.f / 3.f) / (float) numSteps;
            auto toC = ((float) j + 1.f / 3.f) / (float) numSteps;
            visit(PointXZ {origin.x + a.x + (b.x - a.x) * toB + (c.x - a.x) * toC,
                           origin.z + a.z + (b.z - a.z) * toB + (c.z - a.z) * toC});
        }
}

// The tiles with pavement over open water where no street runs, or a tunnel.
Names tilesWithStrayPavement(const Tiles& tiles)
{
    auto& [water, archived, fixed, streets] = city();
    auto names = Names {};

    for (auto& tile: tiles)
        for (auto& layer: tile.ground)
        {
            if (!isPaved(layer))
                continue;

            for (auto first = 0; first < layer.triangleIndices.size(); first += 3)
                forEachPointIn(layer,
                               first,
                               tile.key.origin(),
                               [&](PointXZ point)
                               {
                                   if (!water.isAt(point))
                                       return;

                                   auto street = streets.nearestTo(point);

                                   if (!street || *street == RoadClass::Tunnel)
                                       names.insert(tile.key.name());
                               });
        }

    return names;
}

const auto riverTunnelTiles =
    Names {"10_-24", "5_-25", "6_-25", "7_-24", "7_-25", "8_-24", "9_-24"};

// The bridge to Ellis Island, quays, and edges of land across the rivers.
const auto otherTiles = Names {"-10_24",
                               "-11_24",
                               "-12_24",
                               "-19_-71",
                               "10_16",
                               "10_17",
                               "11_17",
                               "12_6",
                               "12_7",
                               "30_-24"};

auto tPavement = test("OpenWater/onlyTheTunnelsRoadLayOnTheRiver") = []
{
    auto expectedBefore = otherTiles;
    expectedBefore.insert(riverTunnelTiles.begin(), riverTunnelTiles.end());

    check(tilesWithStrayPavement(city().archived) == expectedBefore);
    check(tilesWithStrayPavement(city().fixed) == otherTiles);
};

auto tUnchanged = test("OpenWater/groundOnLandIsUnchanged") = []
{
    constexpr auto step = 0.5f;

    auto& [water, archived, fixed, streets] = city();
    auto changed = Names {};

    for (auto index = 0; index < archived.size(); ++index)
    {
        auto isSame = [](const World::GroundLayer& a, const World::GroundLayer& b)
        {
            return a.surface == b.surface && a.points == b.points
                   && a.triangleIndices == b.triangleIndices
                   && a.skirtIndices == b.skirtIndices;
        };

        auto& tile = archived[index];

        if (std::ranges::equal(tile.ground, fixed[index].ground, isSame))
            continue;

        changed.insert(tile.key.name());
        auto before = Movement::GroundLevels {{tile}};
        auto after = Movement::GroundLevels {{fixed[index]}};
        auto origin = tile.key.origin();
        auto numChangedOnLand = 0;
        auto numOtherChanges = 0;

        for (auto x = 0.13f; x < TileKey::sizeInMetres; x += step)
            for (auto z = 0.17f; z < TileKey::sizeInMetres; z += step)
            {
                auto point = PointXZ {origin.x + x, origin.z + z};
                auto was = before.levelAt(point);
                auto is = after.levelAt(point);

                if (was == is)
                    continue;

                // The quay's edge can come out from under the asphalt.
                auto wasUncovered = !is || is->surface == (int) Surface::Land;

                numChangedOnLand += water.isInsideShoreline(point);
                numOtherChanges +=
                    !was || was->surface != (int) Surface::Asphalt || !wasUncovered;
            }

        check(numChangedOnLand == 0);
        check(numOtherChanges == 0);
    }

    check(changed == riverTunnelTiles);
};

auto tPaint = test("OpenWater/paintOverWaterIsOnARoad") = []
{
    constexpr auto edgeTolerance = 0.5f;

    auto& [water, archived, fixed, streets] = city();
    auto terrain = World::Terrain::embedded();
    auto ground = Movement::GroundLevels {fixed};
    auto strayTiles = Names {};

    for (auto& tile: fixed)
        for (auto& vertex: Shapes::roadMarkingMeshOf(tile, terrain).vertices)
        {
            auto point = PointXZ {vertex.x, vertex.z};
            auto isPavedBeside = [&](float x, float z)
            { return ground.levelAt({point.x + x, point.z + z}).has_value(); };

            if (isPavedBeside(0.f, 0.f) || isPavedBeside(edgeTolerance, 0.f)
                || isPavedBeside(-edgeTolerance, 0.f)
                || isPavedBeside(0.f, edgeTolerance)
                || isPavedBeside(0.f, -edgeTolerance) || !water.isAt(point))
                continue;

            strayTiles.insert(tile.key.name());
        }

    check(strayTiles.empty());
};

auto tLanes = test("OpenWater/trafficCrossesItOnBridgesOnly") = []
{
    auto& [water, archived, fixed, streets] = city();
    auto numOverWater = 0;

    for (auto& tile: archived)
        for (auto& lane: tile.trafficLanes)
            for (auto index = 0; index + 1 < lane.path.size(); ++index)
            {
                auto from = lane.path[index];
                auto to = lane.path[index + 1];
                auto numSteps = (int) std::hypot(to.x - from.x, to.z - from.z) + 1;

                for (auto step = 0; step <= numSteps; ++step)
                {
                    auto share = (float) step / (float) numSteps;
                    auto point = PointXZ {std::lerp(from.x, to.x, share),
                                          std::lerp(from.z, to.z, share)};

                    if (!water.isAt(point))
                        continue;

                    ++numOverWater;
                    auto isNearBridge = std::ranges::any_of(
                        streets.segments.around(point),
                        [&](const World::StreetSegment& street)
                        {
                            return street.roadClass == RoadClass::Bridge
                                   && distanceBetween(street, point)
                                          < Streets::reach;
                        });
                    check(isNearBridge);
                }
            }

    // The Broadway Bridge alone.
    check(numOverWater > 0 && numOverWater < 10);
};
} // namespace OpenWaterTests
