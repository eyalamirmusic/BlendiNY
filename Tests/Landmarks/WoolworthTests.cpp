#include <blendiny/City/CityMeshes.h>
#include <blendiny/Landmarks/LandmarkShape.h>
#include <blendiny/Landmarks/Landmarks.h>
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
#include <limits>
#include <map>
#include <set>
#include <utility>

namespace WoolworthTests
{
using namespace nano;
using namespace blendiny;
using Shapes::RoofDetailMesh;
using Shapes::Vec3;
using World::PointXZ;

constexpr auto woolworthBin = 1087167;
constexpr auto woolworthTile = World::TileKey {0, 7};
constexpr auto baseRoof = 111.39f;
constexpr auto tipAboveTheSea = 252.f;

const Landmarks::Landmark& woolworth()
{
    return *Landmarks::findLandmark(woolworthBin);
}

const World::Terrain& ground()
{
    static const auto shared = World::Terrain::embedded();
    return shared;
}

// One solid, in the landmark's own metres.
struct Part
{
    std::array<Vec3, 3> triangle(int first) const
    {
        auto corner = [&](int index)
        { return mesh.vertices[(int) mesh.indices[first + index]].position; };

        return {corner(0), corner(1), corner(2)};
    }

    // For a convex part.
    bool contains(const Vec3& point) const
    {
        constexpr auto allowed = 0.002f;

        for (auto axis = 0; axis < 3; ++axis)
            if (point[axis] < bounds.minimum[axis] - allowed
                || point[axis] > bounds.maximum[axis] + allowed)
                return false;

        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto [a, b, c] = triangle(first);
            auto facing = cross(b - a, c - a);

            if (dot(facing, point - a) > allowed * eacp::Maths::length(facing))
                return false;
        }

        return true;
    }

    float height() const { return bounds.maximum.y - bounds.minimum.y; }

    RoofDetailMesh mesh;
    EACPModels::Bounds bounds;
};

void addParts(eacp::Vector<Part>& parts,
              const eacp::Vector<Landmarks::Solid>& solids,
              const Landmarks::Frame& axis)
{
    for (auto solid: solids)
    {
        auto copies = std::exchange(solid.copies, 1);
        auto firstTurn = solid.firstTurn;

        for (auto copy = 0; copy < copies; ++copy)
        {
            solid.firstTurn =
                firstTurn
                + eacp::Maths::radians(360.f) * (float) copy / (float) copies;

            auto& part = parts.create();
            Landmarks::addSolids(part.mesh, {solid}, axis);

            for (auto& vertex: part.mesh.vertices)
                part.bounds.include(vertex.position);
        }
    }
}

const eacp::Vector<Part>& allParts()
{
    static const auto shared = []
    {
        auto parts = eacp::Vector<Part> {};
        addParts(parts, woolworth().solids, {woolworth().solidsAxis});

        for (auto& group: woolworth().solidGroups)
            for (auto& place: group.places)
                addParts(parts, group.solids, place);

        return parts;
    }();

    return shared;
}

bool isInATier(const Vec3& point)
{
    return std::ranges::any_of(
        woolworth().tiers,
        [&](const Landmarks::Tier& tier)
        {
            return point.y >= tier.bottom && point.y <= tier.top
                   && Shapes::isInside(tier.outline, {point.x, point.z});
        });
}

bool isInTheBuilding(const Vec3& point, const Part& except)
{
    return isInATier(point)
           || std::ranges::any_of(
               allParts(),
               [&](const Part& part)
               { return &part != &except && part.contains(point); });
}

bool isClosed(const RoofDetailMesh& mesh)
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
        auto from = positionAt(index);
        auto to = positionAt(next);
        ++edges[{from, to}];
        --edges[{to, from}];
    }

    return !edges.empty()
           && std::ranges::all_of(edges,
                                  [](auto& edge) { return edge.second == 0; });
}

double volumeOf(const Part& part)
{
    auto middle = part.bounds.centre();
    auto volume = 0.0;

    for (auto first = 0; first < part.mesh.indices.size(); first += 3)
    {
        auto [a, b, c] = part.triangle(first);
        volume += dot(a - middle, cross(b - middle, c - middle)) / 6.0;
    }

    return volume;
}

int numWrongNormals(const Part& part)
{
    auto numWrong = 0;

    for (auto first = 0; first < part.mesh.indices.size(); first += 3)
    {
        auto [a, b, c] = part.triangle(first);
        auto facing = eacp::Maths::normalize(cross(b - a, c - a));

        for (auto corner = 0; corner < 3; ++corner)
        {
            auto vertex = (int) part.mesh.indices[first + corner];
            numWrong += !(dot(part.mesh.vertices[vertex].normal, facing) > 0.9f);
        }
    }

    return numWrong;
}

float metresOutside(PointXZ point, const World::Ring& ring)
{
    if (Shapes::isInside(ring, point))
        return 0.f;

    auto nearest = std::numeric_limits<float>::max();

    for (auto index = 0; index < ring.size(); ++index)
    {
        auto from = ring[index];
        auto to = ring[(index + 1) % ring.size()];
        auto x = to.x - from.x;
        auto z = to.z - from.z;
        auto along = ((point.x - from.x) * x + (point.z - from.z) * z)
                     / std::max(x * x + z * z, 1e-6f);
        along = std::clamp(along, 0.f, 1.f);
        nearest = std::min(
            nearest,
            std::hypot(point.x - from.x - x * along, point.z - from.z - z * along));
    }

    return nearest;
}

auto tClosed = test("Woolworth/everythingIsClosedAndFacesOutwards") = []
{
    auto numTriangles = 0;

    for (auto& part: allParts())
    {
        check(isClosed(part.mesh));
        check(volumeOf(part) > 0.0);
        check(numWrongNormals(part) == 0);
        numTriangles += part.mesh.indices.size() / 3;
    }

    check(numTriangles > 3000);
    check(numTriangles < 12000);

    for (auto& tier: woolworth().tiers)
    {
        check(Shapes::twiceSignedArea(tier.outline) < 0.0);
        check(tier.faces.size() == tier.outline.size());
        check(tier.top > tier.bottom);
    }
};

auto tStack = test("Woolworth/theWallsRiseWithoutAGap") = []
{
    auto& tiers = woolworth().tiers;
    check(tiers.front().bottom == 0.f);
    check(tiers.back().top == 213.5f);

    for (auto& tier: tiers)
    {
        if (tier.bottom == 0.f)
            continue;

        for (auto corner: tier.outline)
            check(std::ranges::any_of(
                tiers,
                [&](const Landmarks::Tier& lower)
                {
                    return lower.top == tier.bottom
                           && metresOutside(corner, lower.outline) < 0.001f;
                }));
    }
};

auto tTip = test("Woolworth/theTipIs252MetresAboveTheSea") = []
{
    auto mesh = RoofDetailMesh {};
    Landmarks::addSolids(mesh, woolworth(), ground());
    auto bounds = EACPModels::Bounds {};

    for (auto& vertex: mesh.vertices)
        bounds.include(vertex.position);

    check(std::abs(bounds.maximum.y - tipAboveTheSea) < 0.05f);
};

auto tHeld = test("Woolworth/noPartIsLooseInTheAir") = []
{
    for (auto& part: allParts())
        check(std::ranges::any_of(
            part.mesh.vertices,
            [&](auto& vertex) { return isInTheBuilding(vertex.position, part); }));
};

auto tPiers = test("Woolworth/piersStandOnTheLedgesBelowThem") = []
{
    constexpr auto shortestPier = 12.f;
    constexpr auto below = Vec3 {0.f, -0.01f, 0.f};
    auto numPiers = 0;

    for (auto& part: allParts())
    {
        if (part.height() < shortestPier || part.bounds.minimum.y < 0.f
            || part.bounds.minimum.y > 200.f)
            continue;

        auto bottom = part.bounds.minimum.y;
        auto isUpright = std::ranges::all_of(
            part.mesh.vertices,
            [&](auto& vertex)
            {
                return vertex.position.y == bottom
                       || vertex.position.y == part.bounds.maximum.y;
            });

        if (!isUpright)
            continue;

        ++numPiers;

        for (auto& vertex: part.mesh.vertices)
            if (vertex.position.y == bottom)
                check(isInTheBuilding(vertex.position + below, part));
    }

    constexpr auto piersPerStage = 24;
    check(numPiers == 3 * piersPerStage);
};

auto tSurvey = test("Woolworth/theBaseFollowsTheSurveyedOutline") = []
{
    auto tile = World::TileArchive::embedded().load(woolworthTile);
    auto building =
        std::ranges::find(tile.buildings, woolworthBin, &World::Building::bin);
    check(building != tile.buildings.end());

    if (building == tile.buildings.end())
        return;

    auto drawn = World::Ring {};

    for (auto corner: woolworth().tiers.front().outline)
        drawn.add(woolworth().frame.toWorld(corner));

    constexpr auto furthestApart = 0.35f;

    for (auto corner: drawn)
        check(metresOutside(corner, building->outline) < furthestApart);

    for (auto corner: building->outline)
        check(metresOutside(corner, drawn) < furthestApart);
};

auto tWalker = test("Woolworth/aWalkerIsStoppedByItsWalls") = []
{
    auto tile = World::TileArchive::embedded().load(woolworthTile);
    auto numBuildings = tile.buildings.size();
    Landmarks::openStreetLevel(tile.buildings);
    check(tile.buildings.size() == numBuildings);

    auto isStopped = [&](PointXZ local)
    {
        return Movement::Footprints {{&tile, 1}}.contains(
            woolworth().frame.toWorld(local));
    };

    for (auto along: {-20.f, -10.f, 0.f, 10.f, 20.f})
    {
        check(isStopped({29.f, along}));
        check(!isStopped({30.f, along}));
        check(isStopped({along, 21.6f}));
        check(!isStopped({along, 22.6f}));
        check(isStopped({along, -21.6f}));
        check(!isStopped({along, -22.6f}));
    }
};

auto tNeighbours = test("Woolworth/theRestOfItsTileStaysTheSame") = []
{
    auto colours = City::BuildingColours::embedded();
    auto isWoolworth = [](const World::Building& building)
    { return building.bin == woolworthBin; };

    auto tile = World::TileArchive::embedded().load(woolworthTile);
    auto others = tile;
    others.buildings.eraseIf(isWoolworth);
    check(others.buildings.size() == tile.buildings.size() - 1);

    auto positionsOf = [](const auto& vertices)
    {
        auto positions = std::multiset<std::array<float, 3>> {};

        for (auto& [x, y, z]: vertices)
            positions.insert({x, y, z});

        return positions;
    };

    auto cornersIn = [](const auto& mesh)
    {
        auto corners = eacp::Vector<Vec3> {};

        for (auto& vertex: mesh.vertices)
            corners.add(vertex.position);

        return corners;
    };

    auto whole = City::meshesOf({tile, {}, {}}, ground(), colours);
    auto without = City::meshesOf({others, {}, {}}, ground(), colours);

    auto walls = positionsOf(cornersIn(whole.walls));
    auto otherWalls = positionsOf(cornersIn(without.walls));
    check(walls.size() > otherWalls.size());
    check(std::ranges::includes(walls, otherWalls));

    auto roofs = positionsOf(cornersIn(whole.groundAndRoofs));
    auto otherRoofs = positionsOf(cornersIn(without.groundAndRoofs));
    check(roofs.size() > otherRoofs.size());
    check(std::ranges::includes(roofs, otherRoofs));

    check(whole.roofDetails.waterTanks.vertices.size()
          == without.roofDetails.waterTanks.vertices.size());
};

auto tOtherTiles = test("Woolworth/noOtherTileHasIt") = []
{
    auto archive = World::TileArchive::embedded();

    for (auto key: archive.keys())
    {
        auto tile = archive.load(key);
        check(std::ranges::count(tile.buildings, woolworthBin, &World::Building::bin)
              == (key == woolworthTile ? 1 : 0));
    }
};

auto tSetbacks = test("Woolworth/theShaftRisesFlushWithItsBroadwayFront") = []
{
    auto previousWidth = std::numeric_limits<float>::max();
    auto numStages = 0;

    for (auto& tier: woolworth().tiers)
    {
        if (tier.bottom < baseRoof || tier.top < 170.f)
            continue;

        auto bounds = Movement::PlanBounds::of(tier.outline);
        auto width = bounds.highest.x - bounds.lowest.x;
        check(std::abs(bounds.highest.x - 29.21f) < 0.001f);
        check(width < previousWidth);
        previousWidth = width;
        ++numStages;
    }

    check(numStages == 3);
};
} // namespace WoolworthTests
