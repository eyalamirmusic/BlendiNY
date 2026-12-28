#include "TreeShapes.h"

#include "FarTreeCrowns.h"
#include "GroundMesh.h"
#include "TreeCrowns.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <utility>

namespace blendiny::Shapes
{
using World::CrownForm;
using World::PointXZ;

namespace
{
// The random numbers, sizes and tints of trees are from city/trees.js, and the
// leaf colours from city/canopy.js, in Blendi's Manhattan, MIT License, Copyright
// (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto randomRange = 4294967296.0;

std::uint32_t seedPart(float metres, std::uint32_t multiplier)
{
    auto exactMetres = std::round((double) metres * 100.0) / 100.0;
    auto rounded = (std::int64_t) std::floor(exactMetres * 23.0 + 0.5);
    return (std::uint32_t) rounded * multiplier;
}

constexpr auto narrowestTrunk = 0.036;
constexpr auto widestTrunk = 0.94;
constexpr auto unsurveyedTrunk = 0.17;
constexpr auto ordinaryTrunk = 0.238;

struct TreeSize
{
    double height = 0.0;
    double radius = 0.0;
};

double trunkDiameterOf(const World::Tree& tree)
{
    auto diameter = (double) tree.trunkDiameter.value_or((float) unsurveyedTrunk);
    return std::clamp(diameter, narrowestTrunk, widestTrunk);
}

double narrowingOf(const World::TreeTraits& traits)
{
    if (traits.isCompact)
        return 0.82;

    return traits.crown == CrownForm::Upright ? 0.83 : 1.0;
}

TreeSize sizeOf(const World::Tree& tree,
                const World::TreeTraits& traits,
                TreeRandom& random)
{
    auto diameter = trunkDiameterOf(tree);
    auto lowering = traits.isCompact ? 0.78 : 1.0;

    auto height = (2.96 + 9.93 * std::sqrt(diameter)) * lowering
                  * (0.93 + 0.15 * random.next());
    auto radius = (0.11 + 0.89 * std::pow(diameter / ordinaryTrunk, 0.62))
                  * narrowingOf(traits) * (0.94 + 0.12 * random.next());

    return {height, radius};
}

Vec3 leafColourOf(const World::TreeTraits& traits)
{
    if (traits.isReddish)
        return {0.147f, 0.048f, 0.039f};

    switch (traits.crown)
    {
        case CrownForm::OpenFan:
            return {0.165f, 0.229f, 0.056f};
        case CrownForm::Upright:
            return {0.151f, 0.201f, 0.051f};
        case CrownForm::Broad:
            return {0.145f, 0.19f, 0.05f};
        case CrownForm::Ordinary:
            break;
    }

    return {0.148f, 0.196f, 0.052f};
}

constexpr auto barkLinear = Vec3 {0.099f, 0.083f, 0.064f};

Vec3 healthTintOf(World::TreeHealth health)
{
    if (health == World::TreeHealth::Poor)
        return {1.24f, 0.74f, 1.f};

    if (health == World::TreeHealth::Fair)
        return {1.f, 0.91f, 1.f};

    return {1.f, 1.f, 1.f};
}

// Warm olive to blue-green, in bands across the city.
Vec3 bandTintAt(PointXZ position)
{
    auto bands = (double) position.x * 0.217 + (double) position.z * 0.147;
    auto warmth = (float) (bands - std::floor(bands) - 0.5);

    return {1.f + 0.427f * warmth, 1.f + 0.124f * warmth, 1.f - 0.295f * warmth};
}

constexpr auto largestInt16 = 32767.f;
constexpr auto largestUInt8 = 255.f;

std::array<std::int16_t, 3> packLeaf(const Vec3& linear)
{
    auto pack = [](float value)
    {
        auto clamped = std::clamp(value, 0.f, 1.f);
        return (std::int16_t) std::lround(clamped * largestInt16);
    };

    return {pack(linear.x), pack(linear.y), pack(linear.z)};
}

std::array<std::uint8_t, 4> packBark(const Vec3& linear)
{
    auto pack = [](float value)
    { return (std::uint8_t) std::lround(value * largestUInt8); };

    return {pack(linear.x), pack(linear.y), pack(linear.z), 0};
}

constexpr auto centimetresPerMetre = 100.0;

// Finds the highest surface under every tree of one tile at once: the trees are
// few, so each triangle looks for its trees.
class TreeFooting
{
public:
    explicit TreeFooting(const World::Tile& tile)
    {
        auto origin = tile.key.origin();
        stems.reserve(tile.trees.size());

        for (auto index = 0; index < tile.trees.size(); ++index)
        {
            auto [x, z] = tile.trees[index].position;
            stems.add({{toCentimetres((double) x - origin.x),
                        toCentimetres((double) z - origin.z)},
                       index,
                       {}});
        }

        std::ranges::sort(stems, {}, [](const Stem& stem) { return stem.point.x; });

        if (!stems.empty())
            for (auto& layer: tile.ground)
                add(layer);
    }

    // Metres to add to the terrain's height, by the tree's place in the tile.
    eacp::Vector<float> levels() const
    {
        auto result = eacp::Vector<float> {};
        result.resize(stems.size());

        for (auto& stem: stems)
            result[stem.tree] = levelToStandOn(stem.level);

        return result;
    }

private:
    struct Point
    {
        double x = 0.0;
        double z = 0.0;
    };

    struct Stem
    {
        Point point;
        int tree = 0;
        std::optional<float> level;
    };

    static double toCentimetres(double metres)
    {
        return std::round(metres * centimetresPerMetre);
    }

    static float levelToStandOn(std::optional<float> level)
    {
        constexpr auto lowestLevel = -0.22f;
        auto isSunken = level && *level < 0.f && *level >= lowestLevel;
        return isSunken ? *level : 0.f;
    }

    static double doubledArea(Point a, Point b, Point c)
    {
        return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x);
    }

    // The corners turn the way that makes doubledArea() positive.
    static bool contains(const std::array<Point, 3>& corners, Point point)
    {
        // Closes the gaps where one triangle's corner rests on another's edge.
        constexpr auto toleranceInSquareCentimetres = 0.015;

        auto& [a, b, c] = corners;
        return doubledArea(a, b, point) >= -toleranceInSquareCentimetres
               && doubledArea(b, c, point) >= -toleranceInSquareCentimetres
               && doubledArea(c, a, point) >= -toleranceInSquareCentimetres;
    }

    void add(const World::GroundLayer& layer)
    {
        auto level = groundLevelOf(layer.surface);

        auto cornerAt = [&](int index)
        {
            auto point = layer.points[(int) layer.triangleIndices[index]];
            return Point {toCentimetres(point.x), toCentimetres(point.z)};
        };

        for (auto first = 0; first + 2 < layer.triangleIndices.size(); first += 3)
            add({cornerAt(first), cornerAt(first + 1), cornerAt(first + 2)}, level);
    }

    void add(std::array<Point, 3> corners, float level)
    {
        constexpr auto marginInCentimetres = 1.0;

        auto& [a, b, c] = corners;
        auto left = std::min({a.x, b.x, c.x}) - marginInCentimetres;
        auto right = std::max({a.x, b.x, c.x}) + marginInCentimetres;

        auto stem = std::ranges::lower_bound(
            stems, left, {}, [](const Stem& other) { return other.point.x; });

        if (stem == stems.end() || stem->point.x > right)
            return;

        auto area = doubledArea(a, b, c);

        if (area == 0.0)
            return;

        if (area < 0.0)
            std::swap(b, c);

        for (; stem != stems.end() && stem->point.x <= right; ++stem)
        {
            auto isHigher = !stem->level || level > *stem->level;

            if (isHigher && contains(corners, stem->point))
                stem->level = level;
        }
    }

    // In ascending order of x.
    eacp::Vector<Stem> stems;
};

constexpr auto trunkSides = 8;
constexpr auto trunkInsideCrown = 0.35f;
constexpr auto farTrunkRadius = 0.2f;

std::uint32_t addVertex(TreeMesh& mesh, const TreeVertex& vertex)
{
    mesh.vertices.add(vertex);
    return (std::uint32_t) mesh.vertices.size() - 1;
}

void addTriangle(TreeMesh& mesh, std::uint32_t a, std::uint32_t b, std::uint32_t c)
{
    mesh.indices.add(a);
    mesh.indices.add(b);
    mesh.indices.add(c);
}

void addTrunkCap(TreeMesh& mesh, float height, float shade, float upwards)
{
    auto radius = trunkRadiusAt(height);
    auto first = (std::uint32_t) mesh.vertices.size();

    for (auto side = 0; side < trunkSides; ++side)
    {
        auto corner =
            directionAround(side, trunkSides) * radius + Vec3 {0.f, height, 0.f};
        addVertex(mesh, {corner, {0.f, upwards, 0.f}, shade, TreePart::Trunk});
    }

    for (auto side = 1u; side + 1 < trunkSides; ++side)
    {
        if (upwards > 0.f)
            addTriangle(mesh, first, first + side + 1, first + side);
        else
            addTriangle(mesh, first, first + side, first + side + 1);
    }
}

void addTrunk(TreeMesh& mesh, float trunkTop)
{
    auto heights =
        std::array {-rootDepth, 1.3f, trunkTop, trunkTop + trunkInsideCrown};
    auto first = (std::uint32_t) mesh.vertices.size();

    for (auto height: heights)
        for (auto side = 0; side < trunkSides; ++side)
        {
            auto outward = directionAround(side, trunkSides);
            auto position =
                outward * trunkRadiusAt(height) + Vec3 {0.f, height, 0.f};
            auto shade = trunkShadeAt(height, trunkTop);
            addVertex(mesh, {position, outward, shade, TreePart::Trunk});
        }

    for (auto ring = 0u; ring + 1 < heights.size(); ++ring)
        for (auto side = 0u; side < trunkSides; ++side)
        {
            auto next = (side + 1) % trunkSides;
            auto low = first + ring * trunkSides;
            auto high = low + trunkSides;

            addTriangle(mesh, low + side, high + side, high + next);
            addTriangle(mesh, low + side, high + next, low + next);
        }

    addTrunkCap(mesh, heights.front(), 1.f, -1.f);
    addTrunkCap(mesh, heights.back(), trunkShadeAt(trunkTop, trunkTop), 1.f);
}

void addFlatTrunkTriangle(TreeMesh& mesh,
                          const std::array<Vec3, 3>& corners,
                          float trunkTop)
{
    auto& [a, b, c] = corners;
    auto normal = eacp::Maths::normalize(eacp::Maths::cross(b - a, c - a));
    auto first = (std::uint32_t) mesh.vertices.size();

    for (auto& corner: corners)
        addVertex(
            mesh,
            {corner, normal, trunkShadeAt(corner.y, trunkTop), TreePart::Trunk});

    addTriangle(mesh, first, first + 1, first + 2);
}

void addTrunkSpike(TreeMesh& mesh, float trunkTop)
{
    auto baseCorner = [](int side)
    {
        return directionAround(side, 3) * farTrunkRadius
               - Vec3 {0.f, rootDepth, 0.f};
    };

    auto tip = Vec3 {0.f, trunkTop + trunkInsideCrown, 0.f};

    for (auto side = 0; side < 3; ++side)
        addFlatTrunkTriangle(
            mesh, {baseCorner(side), tip, baseCorner(side + 1)}, trunkTop);

    addFlatTrunkTriangle(
        mesh, {baseCorner(0), baseCorner(1), baseCorner(2)}, trunkTop);
}

// Unit sphere points, with one at each pole.
struct Sphere
{
    static Sphere icosahedron()
    {
        constexpr auto ringSize = 5;
        auto ringHeight = 1.f / std::sqrt(5.f);
        auto sphere = Sphere {};

        sphere.points.add({0.f, 1.f, 0.f});

        for (auto ring = 0; ring < 2; ++ring)
            for (auto step = 0; step < ringSize; ++step)
            {
                auto outward = directionAround(2 * step + ring, 2 * ringSize) * 2.f
                               * ringHeight;
                auto height = ring == 0 ? ringHeight : -ringHeight;
                sphere.points.add(outward + Vec3 {0.f, height, 0.f});
            }

        sphere.points.add({0.f, -1.f, 0.f});

        for (auto step = 0u; step < ringSize; ++step)
        {
            auto next = (step + 1) % ringSize;
            auto top = 0u;
            auto upper = 1 + step;
            auto nextUpper = 1 + next;
            auto lower = 1 + ringSize + step;
            auto nextLower = 1 + ringSize + next;
            auto bottom = 1 + 2 * ringSize;

            sphere.faces.add({top, nextUpper, upper});
            sphere.faces.add({upper, nextUpper, lower});
            sphere.faces.add({lower, nextUpper, nextLower});
            sphere.faces.add({(std::uint32_t) bottom, lower, nextLower});
        }

        return sphere;
    }

    Sphere subdivided() const
    {
        auto finer = Sphere {points, {}};
        auto middles =
            std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> {};

        auto middleOf = [&](std::uint32_t a, std::uint32_t b)
        {
            auto [entry, isNew] =
                middles.try_emplace(std::minmax(a, b), finer.points.size());

            if (isNew)
                finer.points.add(
                    eacp::Maths::normalize(points[(int) a] + points[(int) b]));

            return entry->second;
        };

        for (auto [a, b, c]: faces)
        {
            auto ab = middleOf(a, b);
            auto bc = middleOf(b, c);
            auto ca = middleOf(c, a);

            finer.faces.add({a, ab, ca});
            finer.faces.add({ab, b, bc});
            finer.faces.add({ca, bc, c});
            finer.faces.add({ab, bc, ca});
        }

        return finer;
    }

    eacp::Vector<Vec3> points;
    eacp::Vector<std::array<std::uint32_t, 3>> faces;
};

// 1 at the poles, which keeps a clump's full height.
float dentAt(const Vec3& direction, float phase)
{
    constexpr auto depth = 0.1f;
    auto sideways = 1.f - direction.y * direction.y;
    auto wave =
        std::sin(5.f * direction.x + 4.f * direction.y - 6.f * direction.z + phase);

    return 1.f - depth * sideways * (0.5f + 0.5f * wave);
}

void addClump(TreeMesh& mesh,
              const Sphere& sphere,
              const CrownClump& clump,
              const TreeFormLimits& limits)
{
    auto& [centre, extent, phase] = clump;
    auto first = (std::uint32_t) mesh.vertices.size();

    for (auto& direction: sphere.points)
    {
        auto position = centre + direction * extent * dentAt(direction, phase);
        auto normal = eacp::Maths::normalize(direction / extent);
        auto shade = leafShade(position, normal, limits);
        addVertex(mesh, {position, normal, shade, TreePart::Leaf});
    }

    for (auto [a, b, c]: sphere.faces)
        addTriangle(mesh, first + a, first + b, first + c);
}

void addFarCrown(TreeMesh& mesh, CrownForm form)
{
    auto& points = farCrownPointsOf(form);
    auto faces = Sphere::icosahedron().faces;
    auto normals = std::array<Vec3, numFarCrownPoints> {};

    for (auto [a, b, c]: faces)
    {
        auto& corner = points[a].position;
        auto facing = eacp::Maths::cross(points[b].position - corner,
                                         points[c].position - corner);

        for (auto index: {a, b, c})
            normals[index] = normals[index] + facing;
    }

    auto first = (std::uint32_t) mesh.vertices.size();

    for (auto index = std::size_t {0}; index < points.size(); ++index)
    {
        auto& [position, shade] = points[index];
        auto normal = eacp::Maths::normalize(normals[index]);
        addVertex(mesh, {position, normal, shade, TreePart::Leaf});
    }

    for (auto [a, b, c]: faces)
        addTriangle(mesh, first + a, first + b, first + c);
}
} // namespace

TreeRandom::TreeRandom(PointXZ position)
    : state(seedPart(position.x, 941131u) ^ seedPart(position.z, 319201u))
{
}

double TreeRandom::next()
{
    state = state * 1664525u + 1013904223u;
    return state / randomRange;
}

Vec3 TreeInstance::leafColour() const
{
    return Vec3 {(float) leaf[0], (float) leaf[1], (float) leaf[2]} / largestInt16;
}

Vec3 TreeInstance::barkColour() const
{
    return Vec3 {(float) bark[0], (float) bark[1], (float) bark[2]} / largestUInt8;
}

TreeInstance treeInstanceOf(const World::Tree& tree, float groundHeight)
{
    auto traits = World::treeTraits(tree.species);
    auto random = TreeRandom {tree.position};

    auto size = sizeOf(tree, traits, random);
    auto depthRatio = 0.88 + 0.21 * random.next();
    auto yaw = eacp::Maths::twoPi * (float) random.next();
    auto brightness = (float) (0.72 + 0.44 * random.next());

    auto leaf = leafColourOf(traits) * healthTintOf(tree.health)
                * bandTintAt(tree.position) * brightness;

    return {.position = {tree.position.x, groundHeight, tree.position.z},
            .yaw = yaw,
            .scale = {(float) size.radius,
                      (float) size.height / treeTemplateHeight,
                      (float) (size.radius * depthRatio)},
            .leaf = packLeaf(leaf),
            .crownForm = (std::int16_t) traits.crown,
            .bark = packBark(barkLinear)};
}

eacp::Vector<TreeInstance> treeInstancesOf(const World::Tile& tile,
                                           const World::Terrain& terrain)
{
    auto levels = TreeFooting {tile}.levels();
    auto instances = eacp::Vector<TreeInstance> {};
    instances.reserve(tile.trees.size());

    for (auto index = 0; index < tile.trees.size(); ++index)
    {
        auto& tree = tile.trees[index];
        auto height = terrain.heightAt(tree.position) + levels[index];
        instances.add(treeInstanceOf(tree, height));
    }

    std::ranges::stable_sort(instances, {}, &TreeInstance::crownForm);
    return instances;
}

TreeFormLimits treeFormLimits(CrownForm form)
{
    constexpr auto leavesBeyondLimbs = 1.4f;

    switch (form)
    {
        case CrownForm::OpenFan:
            return {2.07f, 7.77f, 2.57f * leavesBeyondLimbs};
        case CrownForm::Upright:
            return {2.46f, 8.16f, 1.82f * leavesBeyondLimbs};
        case CrownForm::Broad:
            return {2.28f, 7.92f, 2.49f * leavesBeyondLimbs};
        case CrownForm::Ordinary:
            break;
    }

    return {2.18f, 8.05f, 2.22f * leavesBeyondLimbs};
}

TreeMesh treeTemplateOf(CrownForm form)
{
    auto limits = treeFormLimits(form);
    auto sphere = Sphere::icosahedron().subdivided();
    auto mesh = TreeMesh {};

    addTrunk(mesh, limits.trunkTop);

    for (auto& clump: crownClumpsOf(form))
        addClump(mesh, sphere, clump, limits);

    return mesh;
}

TreeMesh farTreeTemplateOf(CrownForm form)
{
    auto limits = treeFormLimits(form);
    auto mesh = TreeMesh {};

    addTrunkSpike(mesh, limits.trunkTop);
    addFarCrown(mesh, form);

    return mesh;
}
} // namespace blendiny::Shapes
