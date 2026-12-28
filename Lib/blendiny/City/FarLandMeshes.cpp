#include "FarLandMeshes.h"

#include <blendiny/Shapes/BuildingMesh.h>
#include <blendiny/Shapes/FarBuildings.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <utility>

namespace blendiny::City
{
namespace
{
using Render::Color;
using Render::Mesh;
using Render::Vec3;
using World::FarPointKind;

constexpr auto straightUp = Vec3 {0.f, 1.f, 0.f};

float smoothstep(float from, float to, float value)
{
    auto t = std::clamp((value - from) / (to - from), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

float fraction(float value)
{
    return value - std::floor(value);
}

float srgbFromLinear(float linear)
{
    if (linear <= 0.0031308f)
        return linear * 12.92f;

    return 1.055f * std::pow(linear, 1.f / 2.4f) - 0.055f;
}

Color colourFromLinear(const Vec3& linear)
{
    return {srgbFromLinear(linear.x),
            srgbFromLinear(linear.y),
            srgbFromLinear(linear.z),
            1.f};
}

// 0 to 1, the same for the same place.
float varietyAt(World::PointXZ position)
{
    auto x = fraction(position.x * 0.0131f);
    auto y = fraction(position.z * 0.0167f);
    auto z = fraction(position.x * 0.0097f);
    auto mixed = x * (y + 33.33f) + y * (z + 33.33f) + z * (x + 33.33f);

    return fraction((x + y + 2.f * mixed) * (z + mixed));
}

bool isInNewJersey(World::PointXZ position)
{
    return position.x < -3470.f || (position.x < 0.f && position.z > -10100.f);
}

// 1 on the wooded Palisades and along New Jersey's southern waterfront parks.
float woodedShareAt(const World::FarPoint& point, const Vec3& normal)
{
    auto [x, z] = point.position;

    if (!isInNewJersey(point.position))
        return z < -16500.f ? (1.f - smoothstep(-18400.f, -16500.f, z)) * 0.55f
                            : 0.f;

    auto palisades = 1.f - smoothstep(-3170.f, -2800.f, z);
    auto steepness = smoothstep(0.081f, 0.324f, 1.f - normal.y);
    auto highGround = smoothstep(8.f, 78.f, point.height);
    auto ridge = palisades * (1.13f * steepness + 0.314f * highGround);

    if (z < -14700.f && x > -6860.f)
        ridge = std::max(ridge, (1.f - smoothstep(-15200.f, -14700.f, z)) * 0.94f);

    auto shorePark = z > 2850.f ? 1.f - smoothstep(2900.f, 3600.f, -x) : 0.f;
    return std::clamp(std::max(ridge, shorePark), 0.f, 1.f);
}

// Averages over Blendi's streets, yards and tree crowns, which are far smaller
// than a triangle.
Color groundColourAt(const World::FarPoint& point, const Vec3& normal)
{
    constexpr auto blocks = Vec3 {0.128f, 0.122f, 0.109f};
    constexpr auto woods = Vec3 {0.055f, 0.09f, 0.042f};

    auto brightness = 0.85f + 0.3f * varietyAt(point.position);
    auto wooded = woodedShareAt(point, normal);

    return colourFromLinear((blocks * (1.f - wooded) + woods * wooded) * brightness);
}

const auto quayColour = colourFromLinear({0.06f, 0.074f, 0.068f});

Vec3 positionOf(const World::FarPoint& point)
{
    return {point.position.x, point.height, point.position.z};
}

// The ends of an edge seen from above, the same whichever comes first.
using EdgePlace = std::array<float, 4>;

EdgePlace placeOf(World::PointXZ a, World::PointXZ b)
{
    if (std::pair {b.x, b.z} < std::pair {a.x, a.z})
        std::swap(a, b);

    return {a.x, a.z, b.x, b.z};
}

class FarGroundMesher
{
public:
    explicit FarGroundMesher(const World::FarLand& farToUse)
        : far(farToUse)
    {
    }

    Mesh build()
    {
        for (auto first = 0; first < far.triangleIndices.size(); first += 3)
            sortTriangle({far.triangleIndices[first],
                          far.triangleIndices[first + 1],
                          far.triangleIndices[first + 2]});

        addTops();

        for (auto& wall: walls)
            addWall(wall);

        return std::move(mesh);
    }

private:
    using Triangle = std::array<std::uint32_t, 3>;

    struct QuayWall
    {
        const World::FarPoint& from;
        const World::FarPoint& to;
        float bottom = 0.f;
    };

    struct LandBesideEdge
    {
        World::PointXZ point;
        int numTriangles = 0;
    };

    const World::FarPoint& pointAt(std::uint32_t index) const
    {
        return far.points[(int) index];
    }

    void sortTriangle(Triangle triangle)
    {
        auto isBottom = [&](std::uint32_t index)
        { return pointAt(index).kind == FarPointKind::ShoreBottom; };

        auto numBottoms = std::ranges::count_if(triangle, isBottom);

        if (numBottoms == 0)
            addTop(triangle);

        // The wall's other triangle, with two bottoms, covers the same edge.
        if (numBottoms == 1)
        {
            while (!isBottom(triangle[2]))
                std::ranges::rotate(triangle, triangle.begin() + 1);

            walls.add({pointAt(triangle[0]),
                       pointAt(triangle[1]),
                       pointAt(triangle[2]).height});
        }
    }

    void addTop(Triangle triangle)
    {
        auto a = positionOf(pointAt(triangle[0]));
        auto b = positionOf(pointAt(triangle[1]));
        auto c = positionOf(pointAt(triangle[2]));
        auto doubledArea = cross(b - a, c - a).y;

        if (doubledArea == 0.f)
            return;

        if (doubledArea < 0.f)
            std::swap(triangle[1], triangle[2]);

        tops.add(triangle);

        for (auto corner = 0; corner < 3; ++corner)
        {
            auto from = pointAt(triangle[(std::size_t) corner]).position;
            auto to = pointAt(triangle[(std::size_t) (corner + 1) % 3]).position;
            auto& beside = landBeside[placeOf(from, to)];
            beside.point =
                pointAt(triangle[(std::size_t) (corner + 2) % 3]).position;
            ++beside.numTriangles;
        }
    }

    eacp::Vector<Vec3> topNormals() const
    {
        auto normals = eacp::Vector<Vec3>(far.points.size());

        for (auto& [first, second, third]: tops)
        {
            auto a = positionOf(pointAt(first));
            auto normal = cross(positionOf(pointAt(second)) - a,
                                positionOf(pointAt(third)) - a);

            for (auto index: {first, second, third})
                normals[(int) index] = normals[(int) index] + normal;
        }

        return normals;
    }

    void addTops()
    {
        constexpr auto unused = ~0u;
        auto normals = topNormals();
        auto vertices = eacp::Vector<std::uint32_t> {};
        vertices.reserve(far.points.size());

        for (auto index = 0; index < far.points.size(); ++index)
        {
            auto& point = far.points[index];
            auto isUsed = normals[index].y > 0.f;
            auto normal = isUsed ? normalize(normals[index]) : straightUp;

            vertices.add(isUsed ? mesh.addVertex(positionOf(point),
                                                 normal,
                                                 groundColourAt(point, normal))
                                : unused);
        }

        for (auto& [a, b, c]: tops)
            mesh.addTriangle(
                vertices[(int) a], vertices[(int) b], vertices[(int) c]);
    }

    void addWall(const QuayWall& wall)
    {
        auto from = wall.from.position;
        auto to = wall.to.position;
        auto beside = landBeside.find(placeOf(from, to));

        if (beside == landBeside.end() || beside->second.numTriangles != 1)
            return;

        auto towardsLand = World::PointXZ {beside->second.point.x - from.x,
                                           beside->second.point.z - from.z};
        auto facesLand =
            (from.z - to.z) * towardsLand.x + (to.x - from.x) * towardsLand.z > 0.f;

        if (facesLand)
            std::swap(from, to);

        auto normal = normalize(Vec3 {from.z - to.z, 0.f, to.x - from.x});
        auto addCorner = [&](World::PointXZ point, float y)
        { return mesh.addVertex({point.x, y, point.z}, normal, quayColour); };

        auto top = wall.from.height;
        auto bottomFrom = addCorner(from, wall.bottom);
        auto bottomTo = addCorner(to, wall.bottom);
        auto topTo = addCorner(to, top);
        auto topFrom = addCorner(from, top);

        mesh.addTriangle(bottomFrom, bottomTo, topTo);
        mesh.addTriangle(bottomFrom, topTo, topFrom);
    }

    const World::FarLand& far;
    Mesh mesh;
    eacp::Vector<Triangle> tops;
    eacp::Vector<QuayWall> walls;
    std::map<EdgePlace, LandBesideEdge> landBeside;
};

constexpr auto paintColours =
    std::array<Vec3, World::numFarPaints> {Vec3 {0.219f, 0.109f, 0.078f},
                                           Vec3 {0.293f, 0.225f, 0.171f},
                                           Vec3 {0.364f, 0.332f, 0.283f},
                                           Vec3 {0.265f, 0.255f, 0.237f},
                                           Vec3 {0.117f, 0.205f, 0.25f},
                                           Vec3 {0.054f, 0.104f, 0.14f},
                                           Vec3 {0.24f, 0.313f, 0.35f},
                                           Vec3 {0.08f, 0.064f, 0.055f}};

constexpr auto brickMaterial = Vec3 {0.231f, 0.105f, 0.075f};
constexpr auto tanMaterial = Vec3 {0.34f, 0.245f, 0.167f};
constexpr auto limestoneMaterial = Vec3 {0.45f, 0.402f, 0.324f};
constexpr auto concreteMaterial = Vec3 {0.265f, 0.255f, 0.237f};
constexpr auto blueGlassMaterial = Vec3 {0.117f, 0.205f, 0.25f};
constexpr auto greenGlassMaterial = Vec3 {0.067f, 0.139f, 0.146f};
constexpr auto paleGlassMaterial = Vec3 {0.28f, 0.34f, 0.38f};
constexpr auto darkMaterial = Vec3 {0.067f, 0.051f, 0.042f};
constexpr auto stoneMaterial = Vec3 {0.48f, 0.438f, 0.36f};
constexpr auto metalMaterial = Vec3 {0.2f, 0.218f, 0.227f};

constexpr auto materialColours =
    std::array<Vec3, World::numWaterfrontMaterials> {brickMaterial,
                                                     tanMaterial,
                                                     limestoneMaterial,
                                                     concreteMaterial,
                                                     blueGlassMaterial,
                                                     greenGlassMaterial,
                                                     paleGlassMaterial,
                                                     darkMaterial,
                                                     stoneMaterial,
                                                     blueGlassMaterial,
                                                     darkMaterial,
                                                     blueGlassMaterial,
                                                     metalMaterial,
                                                     greenGlassMaterial};

constexpr auto firstGlassCode = 4;

struct BlockColours
{
    Color walls;
    Color roof;
};

// Walls take the average of the wall and its windows.
BlockColours coloursOf(const Vec3& wall, int code, float variety)
{
    constexpr auto pane = Vec3 {0.035f, 0.044f, 0.05f};
    constexpr auto darkRoof = Vec3 {0.066f, 0.068f, 0.068f};
    constexpr auto paleRoof = Vec3 {0.292f, 0.284f, 0.269f};

    auto paneShare = code < firstGlassCode ? 0.28f : 0.15f;
    auto shaded = wall * (0.72f + 0.54f * variety);
    auto roofPaleness = variety * variety;

    return {
        colourFromLinear(shaded * (1.f - paneShare) + pane * paneShare),
        colourFromLinear(darkRoof * (1.f - roofPaleness) + paleRoof * roofPaleness)};
}

struct ColouredBlocks
{
    void add(const Shapes::Prism& prism,
             const BlockColours& blockColours,
             const World::Terrain& terrain)
    {
        Shapes::addBuilding(shapes, {prism}, terrain);
        colours.add(blockColours);
    }

    Mesh mesh() const
    {
        auto result = Mesh {};
        result.vertices.reserve(shapes.wallVertices.size()
                                + shapes.roofVertices.size());
        result.indices.reserve(shapes.wallIndices.size()
                               + shapes.roofIndices.size());

        for (auto& vertex: shapes.wallVertices)
        {
            auto part = (int) shapes.walls[(int) vertex.wall].part;
            result.addVertex({vertex.x, vertex.y, vertex.z},
                             {vertex.normalX, vertex.normalY, vertex.normalZ},
                             colours[part].walls);
        }

        auto firstRoofVertex = (std::uint32_t) result.vertices.size();

        for (auto& vertex: shapes.roofVertices)
            result.addVertex({vertex.x, vertex.y, vertex.z},
                             straightUp,
                             colours[(int) vertex.part].roof);

        for (auto index: shapes.wallIndices)
            result.indices.add(index);

        for (auto index: shapes.roofIndices)
            result.indices.add(firstRoofVertex + index);

        return result;
    }

    Shapes::BuildingMesh shapes;

    // One per part of `shapes`.
    eacp::Vector<BlockColours> colours;
};

using Square = std::pair<int, int>;

Square squareAround(World::PointXZ position)
{
    constexpr auto metresAcross = 3320.f;

    return {(int) std::floor(position.x / metresAcross),
            (int) std::floor(position.z / metresAcross)};
}
} // namespace

Mesh farGroundOf(const World::FarLand& far)
{
    return FarGroundMesher {far}.build();
}

eacp::Vector<Mesh> farBuildingsOf(const World::FarLand& far,
                                  const World::Terrain& terrain)
{
    constexpr auto largestSeed = 255.f;
    auto squares = std::map<Square, ColouredBlocks> {};

    for (auto& building: far.buildings)
    {
        auto& square = squares[squareAround(building.position)];
        auto variety = varietyAt(building.position);

        for (auto& [prism, paint]: Shapes::tiersOf(building))
        {
            auto& wall = paintColours[(std::size_t) paint];
            square.add(prism, coloursOf(wall, paint, variety), terrain);
        }
    }

    for (auto& block: far.waterfront)
    {
        auto& square = squares[squareAround(block.outline[0])];
        auto& wall = materialColours[(std::size_t) block.material];
        auto variety = (float) block.seed / largestSeed;
        square.add(Shapes::prismOf(block),
                   coloursOf(wall, block.material, variety),
                   terrain);
    }

    auto meshes = eacp::Vector<Mesh> {};

    for (auto& [square, blocks]: squares)
        meshes.add(blocks.mesh());

    return meshes;
}
} // namespace blendiny::City
