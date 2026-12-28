#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Landmarks/RockefellerGardens.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <EACPModels/Maths/Bounds.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <utility>

namespace RockefellerGardensTests
{
using namespace nano;
using namespace blendiny;
using eacp::LOG;
using eacp::Maths::Vec3;
using World::PointXZ;

constexpr auto gardensBin = 1090166;

struct SolidPart
{
    SolidPart(const Landmarks::Solid& solid, const Landmarks::Frame& axis)
        : isGold(solid.isMetal)
    {
        Landmarks::addSolids(mesh, {solid}, axis);

        for (auto& vertex: mesh.vertices)
            bounds.include(vertex.position);
    }

    int numTriangles() const { return mesh.indices.size() / 3; }

    std::array<Vec3, 3> triangle(int index) const
    {
        auto corner = [&](int offset)
        { return mesh.vertices[(int) mesh.indices[index * 3 + offset]].position; };

        return {corner(0), corner(1), corner(2)};
    }

    bool isClosed() const
    {
        using Position = std::array<float, 3>;
        auto edges = std::map<std::pair<Position, Position>, int> {};

        for (auto index = 0; index < numTriangles(); ++index)
        {
            auto corners = triangle(index);

            for (auto from = std::size_t {}; from < 3; ++from)
            {
                auto& a = corners[from];
                auto& b = corners[(from + 1) % 3];
                ++edges[{{a.x, a.y, a.z}, {b.x, b.y, b.z}}];
                --edges[{{b.x, b.y, b.z}, {a.x, a.y, a.z}}];
            }
        }

        return !edges.empty()
               && std::ranges::all_of(edges,
                                      [](auto& edge) { return edge.second == 0; });
    }

    // Nothing for a sheet that is seen from both sides.
    double volume() const
    {
        auto middle = bounds.centre();
        auto sum = 0.0;

        for (auto index = 0; index < numTriangles(); ++index)
        {
            auto [a, b, c] = triangle(index);
            sum += dot(a - middle, cross(b - middle, c - middle)) / 6.0;
        }

        return sum;
    }

    // From 0 at one end to 1 at the other.
    bool crosses(const Vec3& from, const Vec3& to) const
    {
        for (auto index = 0; index < numTriangles(); ++index)
        {
            auto [a, b, c] = triangle(index);
            auto along = to - from;
            auto sideB = b - a;
            auto sideC = c - a;
            auto across = cross(along, sideC);
            auto determinant = dot(sideB, across);

            if (std::abs(determinant) < 1e-9f)
                continue;

            auto offset = from - a;
            auto turned = cross(offset, sideB);
            auto u = dot(offset, across) / determinant;
            auto v = dot(along, turned) / determinant;
            auto share = dot(sideC, turned) / determinant;

            if (u >= 0.f && v >= 0.f && u + v <= 1.f && share > 0.f && share < 1.f)
                return true;
        }

        return false;
    }

    bool isGold = false;
    Shapes::RoofDetailMesh mesh {};
    EACPModels::Bounds bounds {};
};

const Landmarks::Landmark& gardens()
{
    return *Landmarks::findLandmark(gardensBin);
}

// In the landmark's own axes, with the paving at 0.
const eacp::Vector<SolidPart>& gardenParts()
{
    static const auto parts = []
    {
        auto all = eacp::Vector<SolidPart> {};

        for (auto& solid: gardens().solids)
            all.add(SolidPart {solid, {}});

        for (auto& group: gardens().solidGroups)
            for (auto& place: group.places)
                for (auto& solid: group.solids)
                    all.add(SolidPart {solid, place});

        return all;
    }();

    return parts;
}

auto tClosed = test("RockefellerGardens/everyPartIsClosedAndFacesOutwards") = []
{
    for (auto& part: gardenParts())
    {
        check(part.isClosed());
        check(part.volume() > -1e-4);
    }
};

auto tTriangles = test("RockefellerGardens/haveFewEnoughTriangles") = []
{
    auto num = 0;
    auto numOfGold = 0;

    for (auto& part: gardenParts())
    {
        num += part.numTriangles();
        numOfGold += part.isGold ? part.numTriangles() : 0;
    }

    LOG("Rockefeller Center's gardens: ", num, " triangles, of gold ", numOfGold);
    check(num < 40'000);
    check(numOfGold < 15'000);
};

// Every part touches the ground or another part that does.
auto tStanding = test("RockefellerGardens/nothingFloats") = []
{
    constexpr auto reach = 0.01f;
    constexpr auto pavingLevel = 0.01f;

    auto& parts = gardenParts();
    auto held = std::set<int> {};
    auto open = eacp::Vector<int> {};

    auto hold = [&](int index)
    {
        if (held.insert(index).second)
            open.add(index);
    };

    for (auto index = 0; index < parts.size(); ++index)
        if (parts[index].bounds.minimum.y < pavingLevel)
            hold(index);

    auto touches = [](const EACPModels::Bounds& a, const EACPModels::Bounds& b)
    {
        return a.minimum.x < b.maximum.x + reach && b.minimum.x < a.maximum.x + reach
               && a.minimum.y < b.maximum.y + reach
               && b.minimum.y < a.maximum.y + reach
               && a.minimum.z < b.maximum.z + reach
               && b.minimum.z < a.maximum.z + reach;
    };

    for (auto& pole: gardens().thinBars)
    {
        check(pole.from.y < 0.f);

        for (auto index = 0; index < parts.size(); ++index)
        {
            auto half = Vec3 {pole.thickness, 0.f, pole.thickness} * 0.5f;

            if (touches(parts[index].bounds, {pole.from - half, pole.to + half}))
                hold(index);
        }
    }

    for (auto next = 0; next < open.size(); ++next)
        for (auto index = 0; index < parts.size(); ++index)
            if (touches(parts[index].bounds, parts[open[next]].bounds))
                hold(index);

    check((int) held.size() == parts.size());

    for (auto& part: parts)
        check(part.bounds.minimum.y > -0.2f);
};

auto tPrometheus = test("RockefellerGardens/theGoldFigureIsSeenFromFifthAvenue") = []
{
    auto figure = EACPModels::Bounds {};

    for (auto& part: gardenParts())
        if (part.isGold)
        {
            figure.include(part.bounds.minimum);
            figure.include(part.bounds.maximum);
        }

    check(figure.maximum.y > 5.3f);
    check(figure.maximum.y < 6.f);

    // It lies along the rink's end, facing the gardens.
    check(figure.maximum.z - figure.minimum.z > 5.f);
    check(figure.maximum.x < 22.f);

    constexpr auto eye = Vec3 {112.f, 1.7f, -5.58f};
    static constexpr auto beforeTheChest = Vec3 {20.5f, 4.f, -7.2f};
    static constexpr auto beyondTheChest = Vec3 {18.f, 4.f, -7.2f};

    for (auto& part: gardenParts())
        check(!part.crosses(eye, beforeTheChest));

    check(std::ranges::any_of(
        gardenParts(),
        [&](auto& part)
        { return part.isGold && part.crosses(beforeTheChest, beyondTheChest); }));
};

auto tFlags = test("RockefellerGardens/aFlagHangsOnEveryPole") = []
{
    auto& poles = gardens().thinBars;
    auto numNearRink = 0;

    check(poles.size() > 100);

    for (auto& pole: poles)
    {
        auto numHoisted = 0;

        for (auto& solid: gardens().solids)
            if (auto* cloth = std::get_if<Landmarks::Loft>(&solid.shape))
                numHoisted += std::ranges::any_of(
                    cloth->points,
                    [&](auto& point)
                    {
                        return std::hypot(point.at.x - pole.from.x,
                                          point.at.z - pole.from.z)
                               < 0.001f;
                    });

        check(numHoisted == 1);
        numNearRink += pole.from.z > -26.f && pole.from.z < 14.f;
    }

    check(numNearRink > 80);
};

auto tCloths = test("RockefellerGardens/noFlagBlowsIntoTheRedWall") = []
{
    for (auto& solid: gardens().solids)
        if (auto* cloth = std::get_if<Landmarks::Loft>(&solid.shape))
            for (auto& point: cloth->points)
                check(point.at.x < 16.9f || point.at.x > 23.f
                      || std::abs(point.at.z + 6.03f) > 8.5f);
};

auto tWalls = test("RockefellerGardens/aWalkerReachesTheIceThroughTheGates") = []
{
    auto tiles = eacp::Vector<World::Tile> {};

    for (auto key: {World::TileKey {-4, -28}, World::TileKey {-3, -28}})
    {
        auto tile = World::TileArchive::embedded().load(key);
        Landmarks::openStreetLevel(tile.buildings);
        Landmarks::addPaving(tile);
        tiles.add(std::move(tile));
    }

    auto world = Movement::CollisionWorld {Movement::GroundLevels {tiles},
                                           Movement::Footprints {tiles},
                                           World::Terrain::embedded()};

    auto endOfWalk = [&](PointXZ from, PointXZ step, int numSteps)
    {
        auto [x, z] = gardens().frame.toWorld(from);
        auto end = gardens().frame.toWorld({from.x + step.x, from.z + step.z});
        auto place = Movement::PlanVector {x, z};
        auto feet = world.floorHeight({x, z});

        for (auto index = 0; index < numSteps; ++index)
            place = world.translate(place, {end.x - x, end.z - z}, feet);

        auto stepsAlong = ((place.x - x) * (end.x - x) + (place.z - z) * (end.z - z))
                          / (step.x * step.x + step.z * step.z);
        return stepsAlong * std::hypot(step.x, step.z);
    };

    constexpr auto west = PointXZ {-0.1f, 0.f};

    // From the gardens through the uptown gate and over the ice to the boards.
    check(endOfWalk({46.f, -15.6f}, west, 400) > 22.0);

    // Beside the gate, the boards are in the way.
    check(endOfWalk({46.f, -6.f}, west, 400) < 6.0);

    // Through the opening between the flags, from the avenue.
    check(endOfWalk({100.f, -6.f}, west, 520) > 51.0);

    for (auto local: {PointXZ {20.f, -6.f},
                      PointXZ {43.9f, 21.1f},
                      PointXZ {43.9f, -32.7f},
                      PointXZ {33.f, 19.f}})
        check(world.getFootprints().contains(gardens().frame.toWorld(local)));

    // The whole plaza is paved.
    for (auto x = 16.8f; x < 47.f; x += 1.f)
        for (auto z = -36.2f; z < 24.7f; z += 1.f)
        {
            auto ground = world.getGround().levelAt(gardens().frame.toWorld({x, z}));
            check(ground && ground->surface == (int) World::Surface::Stone);
        }
};
} // namespace RockefellerGardensTests
