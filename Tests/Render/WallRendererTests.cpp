#include "Offscreen.h"

#include <blendiny/Render/WallRenderer.h>

#include <array>
#include <cmath>

using namespace nano;

namespace WallRendererTests
{
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
constexpr auto tilesInScene = 2;
constexpr auto buildingsInTile = 2;
constexpr auto wallsOfBuilding = 3;
constexpr auto columns = tilesInScene * buildingsInTile;

constexpr auto wallSpacing = 3.f;
constexpr auto wallHalfSize = 1.f;

const auto buildingColours = std::array {Color::fromRGB(0x904e3c),
                                         Color::fromRGB(0x4080c0),
                                         Color::fromRGB(0xbcbcbc),
                                         Color::fromRGB(0x40a040)};

constexpr auto buildingTypes = std::array {3, 9, 0, 5};

// A wall whose quad only shows the masonry between two piers, below the first sill
// and too high for the street to take light from it.
constexpr auto farLargerThanTheQuad = 1'000.f;
constexpr auto pastThePier = 0.2f;
constexpr auto aboveTheStreet = 17.f;

// Each building of the scene is a column of walls, all facing south.
struct WallPlace
{
    int columnInScene() const { return tile * buildingsInTile + building; }
    int frontage() const { return (columnInScene() + row) % 3; }

    Vec3 centre() const
    {
        return {((float) columnInScene() - (float) (columns - 1) * 0.5f)
                    * wallSpacing,
                (float) (row - 1) * wallSpacing,
                -12.f};
    }

    int tile = 0;
    int building = 0;
    int row = 0;
};

template <typename Visit>
void forEachWall(const Visit& visit)
{
    for (auto tile = 0; tile < tilesInScene; ++tile)
        for (auto building = 0; building < buildingsInTile; ++building)
            for (auto row = 0; row < wallsOfBuilding; ++row)
                visit(WallPlace {tile, building, row});
}

BuildingRecord recordOfColumn(int column)
{
    const auto [red, green, blue, alpha] = buildingColours[(std::size_t) column];

    auto record = BuildingRecord {};
    record.type = (std::uint8_t) buildingTypes[(std::size_t) column];
    record.colour = eacp::GPU::UNorm8x4::fromFloats(red, green, blue, alpha);

    // Neighbours of the fields that are read.
    record.tint = 0xff;
    record.finish = 0xff;
    record.strips = (StripStyle) 0xff;

    return record;
}

void addQuad(WallMesh& mesh, const Vec3& centre, std::uint32_t wall)
{
    const auto first = (std::uint32_t) mesh.vertices.size();

    for (auto [x, y]: {std::pair {-1.f, -1.f}, {1.f, -1.f}, {1.f, 1.f}, {-1.f, 1.f}})
    {
        const auto position =
            centre + Vec3 {x * wallHalfSize, y * wallHalfSize, 0.f};
        mesh.vertices.add({position,
                           pastThePier + (x + 1.f) * wallHalfSize,
                           packedNormal(south),
                           {wall}});
        mesh.bounds.include(position);
    }

    mesh.indices.add({first, first + 1, first + 2, first, first + 2, first + 3});
}

// Records are stored in the opposite order to the quads, so that a wall cannot
// find its record by its place in the vertices.
WallMesh tileOfWalls(int tile)
{
    auto mesh = WallMesh {};

    for (auto building = 0; building < buildingsInTile; ++building)
        mesh.buildings.add(recordOfColumn(tile * buildingsInTile + building));

    mesh.walls.resize(buildingsInTile * wallsOfBuilding);

    forEachWall(
        [&](const WallPlace& place)
        {
            if (place.tile != tile)
                return;

            const auto index = mesh.walls.size() - 1
                               - (place.building * wallsOfBuilding + place.row);

            auto& record = mesh.walls[index];
            record.building = (std::uint32_t) place.building;
            record.frontage = (std::uint8_t) place.frontage();
            record.width = farLargerThanTheQuad;
            record.floors = 0xff;
            record.rise = farLargerThanTheQuad * (float) (record.floors - 1);
            record.floorY = place.centre().y - wallHalfSize - aboveTheStreet;
            record.spare = 0xffff;

            addQuad(mesh, place.centre(), (std::uint32_t) index);
        });

    return mesh;
}

Mat4 viewOfScene()
{
    return Mat4::perspectiveReversedZ(1.f, std::numbers::pi_v<float> / 3.f, 0.09f)
           * Mat4::lookAt({}, north, upwards);
}

struct WallView final : eacp::GPU::GPUView
{
    explicit WallView(int samples, WallColours colours = WallColours::building)
        : walls(samples, colours)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});
    }

    void render(eacp::GPU::Frame& frame) override
    {
        {
            auto pass = scene.beginPass(frame, {});
            walls.draw(pass, viewOfScene());
        }

        scene.present(frame);
    }

    Image imageNow()
    {
        auto image = renderToImage(1.f);
        check(image.isValid());
        return image;
    }

    WallRenderer walls;
    SceneTarget scene;
};

Color pixelOf(const Image& image, const WallPlace& place)
{
    const auto [x, y, z] = place.centre();
    const auto clip = viewOfScene() * eacp::Maths::Vec4 {x, y, z, 1.f};
    const auto across = (clip.x / clip.w + 1.f) * 0.5f;
    const auto down = (1.f - clip.y / clip.w) * 0.5f;

    return image.at((int) (across * (float) imageSize),
                    (int) (down * (float) imageSize));
}

// The colour of a party wall.
Color weathered(const Color& srgb)
{
    auto scaled = [](float channel, float factor)
    {
        const auto linear = std::pow((channel + 0.055f) / 1.055f, 2.4f) * factor;
        return 1.055f * std::pow(linear, 1.f / 2.4f) - 0.055f;
    };

    return {scaled(srgb.r, 0.78f), scaled(srgb.g, 0.752f), scaled(srgb.b, 0.71f)};
}

bool isSamePixel(const Color& a, const Color& b)
{
    constexpr auto oneStep = 1.01f / 255.f;
    return eacp::Testing::isNearColor(a, b, oneStep);
}

// The same quads drawn by MeshRenderer, which reads its colours from vertices.
template <typename ColourOf>
Image meshesColouredBy(OffscreenView& view, const ColourOf& colourOf)
{
    forEachWall(
        [&](const WallPlace& place)
        {
            auto quad = Mesh {};
            addBoxFace(quad,
                       place.centre() - south * wallHalfSize,
                       wallHalfSize,
                       south,
                       {1.f, 0.f, 0.f},
                       colourOf(place));
            view.renderer.add(quad);
        });

    view.viewProjection = viewOfScene();
    return view.imageNow();
}

template <typename ColourOf>
void checkEveryWallShows(OffscreenView& view,
                         WallColours colours,
                         const ColourOf& colourOf)
{
    auto wallView = WallView {view.scene.sampleCount(), colours};

    for (auto tile = 0; tile < tilesInScene; ++tile)
        wallView.walls.add(tileOfWalls(tile));

    const auto image = wallView.imageNow();
    const auto expected = meshesColouredBy(view, colourOf);

    forEachWall(
        [&](const WallPlace& place)
        {
            check(!isUntouched(pixelOf(image, place)));
            check(isSamePixel(pixelOf(image, place), pixelOf(expected, place)));
        });
}
} // namespace

auto tBuildingColour = test("WallRenderer/wallsShowTheColourOfTheirBuilding") =
    onGpu(
        [](OffscreenView& view)
        {
            checkEveryWallShows(
                view,
                WallColours::building,
                [](const WallPlace& place)
                {
                    const auto colour =
                        buildingColours[(std::size_t) place.columnInScene()];
                    return place.frontage() == 0 ? weathered(colour) : colour;
                });
        });

auto tTypeColour = test("WallRenderer/theTypeViewReadsEachWallsBuilding") = onGpu(
    [](OffscreenView& view)
    {
        checkEveryWallShows(
            view,
            WallColours::type,
            [](const WallPlace& place)
            {
                return wallTypeColour(
                    buildingTypes[(std::size_t) place.columnInScene()]);
            });
    });

auto tFrontageColour = test("WallRenderer/theFrontageViewReadsEachWallsRecord") =
    onGpu(
        [](OffscreenView& view)
        {
            checkEveryWallShows(view,
                                WallColours::frontage,
                                [](const WallPlace& place)
                                { return wallFrontageColour(place.frontage()); });
        });

auto tWallCounts = test("WallRenderer/onlyMeshesInViewAreCounted") = onGpu(
    [](OffscreenView& view)
    {
        auto wallView = WallView {view.scene.sampleCount()};
        auto behind = WallMesh {};
        behind.walls.add({});
        behind.buildings.add({});
        addQuad(behind, {0.f, 0.f, 12.f}, 0);

        wallView.walls.add(tileOfWalls(0));
        wallView.walls.add(behind);
        wallView.imageNow();

        check(wallView.walls.meshCount() == 2);
        check(wallView.walls.lastDrawn().meshes == 1);
        check(wallView.walls.lastDrawn().triangles
              == buildingsInTile * wallsOfBuilding * 2);
    });

auto tWallBytes = test("WallRenderer/gpuBytesCoverTheRecordsToo") = onGpu(
    [](OffscreenView& view)
    {
        auto wallView = WallView {view.scene.sampleCount()};
        wallView.walls.add({});
        check(wallView.walls.meshCount() == 0);
        check(wallView.walls.gpuBytes() == 0);

        constexpr auto numWalls = buildingsInTile * wallsOfBuilding;
        constexpr auto bytesPerWall =
            4 * sizeof(WallVertex) + 6 * sizeof(std::uint16_t) + sizeof(WallRecord);

        wallView.walls.add(tileOfWalls(0));
        check(wallView.walls.gpuBytes()
              == (std::int64_t) (numWalls * bytesPerWall
                                 + buildingsInTile * sizeof(BuildingRecord)));
    });
} // namespace WallRendererTests
