#include <blendiny/Shapes/GroundMesh.h>
#include <blendiny/Shapes/TreeShapes.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <tuple>
#include <utility>

using namespace nano;
using namespace blendiny;

namespace TreeShapesTests
{
using eacp::Maths::Vec3;
using World::CrownForm;

constexpr auto allForms = std::array {
    CrownForm::OpenFan, CrownForm::Ordinary, CrownForm::Upright, CrownForm::Broad};

constexpr auto ordinarySpecies = 2;
constexpr auto compactSpecies = 13;
constexpr auto ginkgo = 3;
constexpr auto redSpecies = 103;
constexpr auto compactRedSpecies = 34;
constexpr auto broadSpecies = 4;
constexpr auto honeylocust = 1;

bool isNear(double value, double expected, double tolerance = 0.0001)
{
    return std::abs(value - expected) <= tolerance;
}

bool isNear(const Vec3& value, const Vec3& expected, double tolerance = 0.0001)
{
    return isNear(value.x, expected.x, tolerance)
           && isNear(value.y, expected.y, tolerance)
           && isNear(value.z, expected.z, tolerance);
}

World::Tree makeTree(int species,
                     World::PointXZ position = {},
                     std::optional<float> trunkDiameter = 0.254f)
{
    return {position, trunkDiameter, species, World::TreeHealth::Good};
}

Shapes::TreeInstance place(int species)
{
    return Shapes::treeInstanceOf(makeTree(species), 0.f);
}

bool drawsAre(World::PointXZ position, const std::array<double, 5>& expected)
{
    auto random = Shapes::TreeRandom {position};
    return std::ranges::all_of(
        expected, [&](double draw) { return isNear(random.next(), draw, 1e-12); });
}

// Two triangles, over the whole width of the tile, from one z to another.
World::GroundLayer makeStrip(int surface, float fromZ, float toZ)
{
    return {.surface = surface,
            .points = {{0.f, fromZ}, {0.f, toZ}, {160.f, toZ}, {160.f, fromZ}},
            .triangleIndices = {0, 1, 2, 0, 2, 3}};
}

using WeldedPoint = std::tuple<long, long, long>;

WeldedPoint welded(const Vec3& point)
{
    auto weld = [](float value) { return std::lround(value * 10000.f); };
    return {weld(point.x), weld(point.y), weld(point.z)};
}

// Every edge is crossed equally often in each direction.
bool isClosed(const Shapes::TreeMesh& mesh)
{
    auto balance = std::map<std::pair<WeldedPoint, WeldedPoint>, int> {};

    for (auto first = 0; first < mesh.indices.size(); first += 3)
        for (auto corner = 0; corner < 3; ++corner)
        {
            auto pointAt = [&](int index)
            {
                auto vertex = (int) mesh.indices[first + index % 3];
                return welded(mesh.vertices[vertex].position);
            };

            auto from = pointAt(corner);
            auto to = pointAt(corner + 1);

            if (from == to)
                return false;

            ++balance[{from, to}];
            --balance[{to, from}];
        }

    return std::ranges::all_of(balance, [](auto& edge) { return edge.second == 0; });
}

bool facesOutward(const Shapes::TreeMesh& mesh)
{
    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto& a = mesh.vertices[(int) mesh.indices[first]];
        auto& b = mesh.vertices[(int) mesh.indices[first + 1]];
        auto& c = mesh.vertices[(int) mesh.indices[first + 2]];
        auto front = cross(b.position - a.position, c.position - a.position);

        for (auto* vertex: {&a, &b, &c})
            if (dot(front, vertex->normal) <= 0.f)
                return false;
    }

    return true;
}

double enclosedVolume(const Shapes::TreeMesh& mesh)
{
    auto volume = 0.0;

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto pointAt = [&](int index)
        { return mesh.vertices[(int) mesh.indices[first + index]].position; };

        volume += dot(pointAt(0), cross(pointAt(1), pointAt(2))) / 6.0;
    }

    return volume;
}

bool staysInsideLimits(const Shapes::TreeMesh& mesh,
                       const Shapes::TreeFormLimits& limits)
{
    constexpr auto rounding = 0.001f;

    return std::ranges::all_of(mesh.vertices,
                               [&](const Shapes::TreeVertex& vertex)
                               {
                                   auto [x, y, z] = vertex.position;
                                   auto fromAxis = std::hypot(x, z);

                                   if (vertex.part == Shapes::TreePart::Trunk)
                                       return fromAxis <= 0.21f && y >= -0.12f
                                              && y < limits.crownTop - 1.f;

                                   return fromAxis <= limits.crownRadius + rounding
                                          && y >= limits.trunkTop - rounding
                                          && y <= limits.crownTop + rounding;
                               });
}

float highestPoint(const Shapes::TreeMesh& mesh)
{
    auto highest = 0.f;

    for (auto& vertex: mesh.vertices)
        highest = std::max(highest, vertex.position.y);

    return highest;
}

float medianOf(eacp::Vector<float> values)
{
    auto middle = values.begin() + values.size() / 2;
    std::nth_element(values.begin(), middle, values.end());
    return *middle;
}

auto tTreeRandom = test("TreeShapes/randomMatchesNumbersWorkedOutByHand") = []
{
    check(drawsAre({0.f, 0.f},
                   {0.23606797284446657,
                    0.278566908556968,
                    0.8195337599609047,
                    0.6678668977692723,
                    0.3840773708652705}));

    // 23 times half a metre is a tie, which goes up on both sides of zero.
    check(drawsAre({-0.5f, 0.5f},
                   {0.39834661362692714,
                    0.13311533373780549,
                    0.03695789352059364,
                    0.5737803389783949,
                    0.954805985558778}));

    check(drawsAre({1234.56f, -7890.12f},
                   {0.8041041523683816,
                    0.7002889532595873,
                    0.705992387374863,
                    0.21466311672702432,
                    0.36043802299536765}));
};

auto tMedianTree = test("TreeShapes/medianTreeIsEightMetresHighAndWide") = []
{
    auto tree = Shapes::treeInstanceOf(makeTree(ordinarySpecies), 12.5f);

    check(isNear(tree.position, {0.f, 12.5f, 0.f}));
    check(isNear(tree.scale, {1.009091f, 0.873758f, 1.061666f}));
    check(isNear(tree.yaw, 4.196331));
    check(tree.crown() == CrownForm::Ordinary);
};

auto tTrunkLimits = test("TreeShapes/oddTrunksAreClampedOrReplaced") = []
{
    auto scaleFor = [](std::optional<float> diameter)
    {
        return Shapes::treeInstanceOf(makeTree(ordinarySpecies, {}, diameter), 0.f)
            .scale;
    };

    check(isNear(scaleFor({}), scaleFor(0.17f)));
    check(isNear(scaleFor(0.01f), scaleFor(0.036f)));
    check(isNear(scaleFor(1.194f), scaleFor(0.94f)));
    check(scaleFor(0.94f).y > scaleFor(0.036f).y);
};

auto tTreeSizes = test("TreeShapes/compactAndUprightTreesAreSmaller") = []
{
    auto ordinary = place(ordinarySpecies).scale;

    check(
        isNear(place(compactSpecies).scale, ordinary * Vec3 {0.82f, 0.78f, 0.82f}));
    check(isNear(place(ginkgo).scale, ordinary * Vec3 {0.83f, 1.f, 0.83f}));
    check(isNear(place(broadSpecies).scale, ordinary));
};

auto tTreeColours = test("TreeShapes/leavesTakeTheirSpeciesColour") = []
{
    check(isNear(place(ordinarySpecies).leafColour(),
                 {0.103481f, 0.163440f, 0.053046f}));
    check(isNear(place(redSpecies).leafColour(), {0.102781f, 0.040026f, 0.039785f}));
    check(place(redSpecies).crown() == CrownForm::Broad);
    check(place(compactRedSpecies).leaf == place(redSpecies).leaf);

    check(isNear(
        place(ordinarySpecies).barkColour(), {0.099f, 0.083f, 0.064f}, 0.002));
};

auto tTreeHealth = test("TreeShapes/unhealthyLeavesLoseTheirGreen") = []
{
    auto colourAt = [](World::TreeHealth health)
    {
        auto tree = makeTree(ordinarySpecies);
        tree.health = health;
        return Shapes::treeInstanceOf(tree, 0.f).leafColour();
    };

    auto good = colourAt(World::TreeHealth::Good);

    check(
        isNear(colourAt(World::TreeHealth::Poor), good * Vec3 {1.24f, 0.74f, 1.f}));
    check(isNear(colourAt(World::TreeHealth::Fair), good * Vec3 {1.f, 0.91f, 1.f}));
    check(colourAt(World::TreeHealth::Unknown) == good);
};

auto tTreeFooting = test("TreeShapes/treesStandOnSunkenSurfacesOnly") = []
{
    constexpr auto pavement = 1;
    constexpr auto land = 2;
    constexpr auto park = 3;
    constexpr auto stone = 5;

    auto tile = World::Tile {};
    tile.ground = {makeStrip(land, 0.f, 100.f),
                   makeStrip(park, 20.f, 40.f),
                   makeStrip(pavement, 40.f, 60.f),
                   makeStrip(stone, 60.f, 80.f)};

    constexpr auto bareGround = 120.f;

    for (auto z: {10.f, 30.f, 50.f, 70.f, bareGround})
        tile.trees.add(makeTree(ordinarySpecies, {50.f, z}));

    auto terrain = World::Terrain::embedded();
    auto trees = Shapes::treeInstancesOf(tile, terrain);

    auto levelOf = [&](int index)
    {
        auto [x, y, z] = trees[index].position;
        return y - terrain.heightAt({x, z});
    };

    check(trees.size() == 5);
    check(isNear(levelOf(0), Shapes::groundLevelOf(land)));
    check(isNear(levelOf(1), Shapes::groundLevelOf(park)));
    check(isNear(levelOf(2), 0.0));
    check(isNear(levelOf(3), 0.0));
    check(isNear(levelOf(4), 0.0));
};

auto tTreeOrder = test("TreeShapes/tileTreesAreGroupedByCrown") = []
{
    auto tile = World::Tile {};

    for (auto species: {broadSpecies,
                        ordinarySpecies,
                        honeylocust,
                        ginkgo,
                        ordinarySpecies,
                        honeylocust})
        tile.trees.add(makeTree(species, {(float) tile.trees.size(), 5.f}));

    auto order = eacp::Vector<int> {};

    for (auto& tree: Shapes::treeInstancesOf(tile, World::Terrain::embedded()))
        order.add((int) tree.position.x);

    check(order == eacp::Vector<int> {2, 5, 1, 4, 3, 0});
};

auto tTreeTemplates = test("TreeShapes/templatesAreClosedAndFaceOutward") = []
{
    for (auto form: allForms)
    {
        auto nearby = Shapes::treeTemplateOf(form);
        auto distant = Shapes::farTreeTemplateOf(form);

        for (auto* mesh: {&nearby, &distant})
        {
            check(isClosed(*mesh));
            check(facesOutward(*mesh));
            check(enclosedVolume(*mesh) > 10.0);
        }

        check(nearby.indices.size() / 3 <= 460);
        check(distant.indices.size() / 3 == 24);
    }
};

auto tTreeLimits = test("TreeShapes/templatesFillTheirLimits") = []
{
    for (auto form: allForms)
    {
        auto limits = Shapes::treeFormLimits(form);

        for (auto& mesh:
             {Shapes::treeTemplateOf(form), Shapes::farTreeTemplateOf(form)})
        {
            check(staysInsideLimits(mesh, limits));
            check(isNear(highestPoint(mesh), limits.crownTop, 0.001));
        }

        check(limits.crownTop < Shapes::treeTemplateHeight);
    }
};

auto tTreeShade = test("TreeShapes/crownsAreDarkerUnderneath") = []
{
    for (auto form: allForms)
        for (auto& mesh:
             {Shapes::treeTemplateOf(form), Shapes::farTreeTemplateOf(form)})
        {
            auto facingUp = eacp::Vector<float> {};
            auto facingDown = eacp::Vector<float> {};

            for (auto& vertex: mesh.vertices)
            {
                check(vertex.shade > 0.25f && vertex.shade <= 1.f);
                check(isNear(length(vertex.normal), 1.0));

                if (vertex.part == Shapes::TreePart::Leaf)
                    (vertex.normal.y > 0.f ? facingUp : facingDown)
                        .add(vertex.shade);
            }

            check(medianOf(facingUp) > medianOf(facingDown) + 0.15f);
        }
};

auto tCityTrees = test("TreeShapes/wholeCityHasEveryTree") = []
{
    auto terrain = World::Terrain::embedded();
    auto tiles = World::TileArchive::embedded().loadAll();

    auto numPerForm = std::array<int, allForms.size()> {};
    auto numSunken = 0;
    auto numOutsideTheirTile = 0;
    auto heights = eacp::Vector<float> {};
    auto widths = eacp::Vector<float> {};

    for (auto& tile: tiles)
    {
        auto origin = tile.key.origin();

        for (auto& instance: Shapes::treeInstancesOf(tile, terrain))
        {
            auto [x, y, z] = instance.position;
            auto level = y - terrain.heightAt({x, z});

            ++numPerForm[(std::size_t) instance.crown()];
            numSunken += level < -0.05f ? 1 : 0;

            auto isAtHome = x >= origin.x && x <= origin.x + 160.f && z >= origin.z
                            && z <= origin.z + 160.f;
            numOutsideTheirTile += isAtHome ? 0 : 1;

            heights.add(instance.scale.y * Shapes::treeTemplateHeight);
            widths.add(instance.scale.x * 7.3f);
        }
    }

    check(heights.size() == 141814);
    check(numOutsideTheirTile == 0);
    check(isNear(medianOf(heights), 8.0, 0.2));
    check(isNear(medianOf(widths), 7.5, 0.3));
    check(numPerForm == std::array {33215, 55144, 19087, 34368});
    check(numSunken == 75000);
};
} // namespace TreeShapesTests
