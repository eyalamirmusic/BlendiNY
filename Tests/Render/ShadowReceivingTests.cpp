#include "Offscreen.h"

#include <blendiny/Render/RoadPaintRenderer.h>
#include <blendiny/Render/ShadowCaster.h>
#include <blendiny/Render/WallRenderer.h>

using namespace nano;

namespace ShadowReceivingTests
{
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
constexpr auto shadowLengthPerHeight = 0.787f;
constexpr auto towerHeight = 100.f;
constexpr auto towerHalfWidth = 10.f;
constexpr auto groundHalfWidth = 1000.f;

constexpr auto sunlitRoof = 0xd6d3d1;
constexpr auto shadowedRoof = 0x5f7086;
constexpr auto sunlitSouthWall = 0xcbc6c0;
constexpr auto shadowedWall = 0x6a6a70;

// So large that a quad only shows the masonry below the first sill.
constexpr auto metresPerStorey = 1000.f;

const auto grey = Color::fromRGB(0xbcbcbc);
const auto towardsSun = lightAt({}, 0.f).towardsSun;
const auto awayFromSun = normalize(Vec3 {-towardsSun.x, 0.f, -towardsSun.z});

const auto besideTheTower = awayFromSun * 30.f;
const auto whereTheRoofShades = awayFromSun * (towerHeight * shadowLengthPerHeight);
const auto inTheOpen = Vec3 {-300.f, 0.f, 0.f};

struct Rectangle
{
    template <typename Visit>
    void forEachCorner(const Visit& visit) const
    {
        const auto up = normal.y > 0.5f ? north : upwards;
        const auto right = cross(up, normal);

        for (auto [x, y]:
             {std::pair {-1.f, -1.f}, {1.f, -1.f}, {1.f, 1.f}, {-1.f, 1.f}})
            visit(centre + right * (x * halfWidth) + up * (y * halfHeight));
    }

    Vec3 centre;
    Vec3 normal;
    float halfWidth = 1.f;
    float halfHeight = 1.f;
};

Mesh meshOf(const Rectangle& shape)
{
    auto mesh = Mesh {};
    shape.forEachCorner([&](const Vec3& corner)
                        { mesh.addVertex(corner, shape.normal, grey); });
    mesh.addTriangle(0, 1, 2);
    mesh.addTriangle(0, 2, 3);

    return mesh;
}

// A square of the ground's own colour, so that it only shows by its light.
RoadPaintMesh greyPaintAt(const Vec3& place)
{
    using namespace eacp::GPU;

    constexpr auto size = 2.f;
    auto mesh = RoadPaintMesh {};

    mesh.add({.centre = place,
              .direction = {0.f, -1.f},
              .length = size,
              .width = size,
              .colour = UNorm8x4::fromFloats(grey.r, grey.g, grey.b, 1.f)},
             upwards,
             {{{-1.f, -1.f, place.y},
               {1.f, -1.f, place.y},
               {1.f, 1.f, place.y},
               {-1.f, 1.f, place.y}}});

    return mesh;
}

WallRecord plainStreetFront()
{
    // So high up its storey that the street takes no light from it.
    constexpr auto footBelowGround = 17.f;

    auto wall = WallRecord {};
    wall.floorY = -footBelowGround;
    wall.frontage = 2;
    wall.width = metresPerStorey;
    wall.rise = metresPerStorey;

    return wall;
}

WallMesh wallsOf(std::initializer_list<Rectangle> shapes)
{
    constexpr auto garageWithoutTrim = 9;

    auto building = BuildingRecord {};
    building.type = garageWithoutTrim;
    building.colour = eacp::GPU::UNorm8x4::fromFloats(grey.r, grey.g, grey.b, 1.f);

    auto mesh = WallMesh {};
    mesh.buildings.add(building);
    mesh.walls.add(plainStreetFront());

    for (const auto& shape: shapes)
    {
        const auto first = (std::uint32_t) mesh.vertices.size();

        shape.forEachCorner(
            [&](const Vec3& corner)
            {
                mesh.vertices.add({corner, 0.f, packedNormal(shape.normal), {0}});
                mesh.bounds.include(corner);
            });

        mesh.indices.add({first, first + 1, first + 2, first, first + 2, first + 3});
    }

    return mesh;
}

Rectangle towerSide(const Vec3& normal)
{
    return {.centre = normal * towerHalfWidth + upwards * (towerHeight * 0.5f),
            .normal = normal,
            .halfWidth = towerHalfWidth,
            .halfHeight = towerHeight * 0.5f};
}

WallMesh towerWalls()
{
    return wallsOf({towerSide(north),
                    towerSide(south),
                    towerSide(west),
                    towerSide(west * -1.f)});
}

Mesh towerRoof()
{
    return meshOf({.centre = upwards * towerHeight,
                   .normal = upwards,
                   .halfWidth = towerHalfWidth,
                   .halfHeight = towerHalfWidth});
}

// A plate that faces south, standing on the ground.
Rectangle plateAt(const Vec3& foot)
{
    return {.centre = foot + upwards, .normal = south};
}

// The front of a glass tower with light frames and a heavy upright in every third
// bay, facing south.
WallMesh glassFrontAt(const Vec3& foot)
{
    const auto shape = Rectangle {.centre = foot + upwards * 3.5f,
                                  .normal = south,
                                  .halfWidth = 3.f,
                                  .halfHeight = 3.5f};
    auto mesh = wallsOf({shape});
    mesh.buildings[0].type = 7;
    mesh.buildings[0].finish = 6;

    auto& wall = mesh.walls[0];
    wall.floorY = foot.y;
    wall.width = shape.halfWidth * 2.f;
    wall.rise = shape.halfHeight * 2.f;
    wall.firstStorey = 0.f;
    wall.floors = 3;

    for (auto& vertex: mesh.vertices)
        vertex.along = vertex.position.x - shape.centre.x + shape.halfWidth;

    return mesh;
}

float largestDifference(const Color& a, const Color& b)
{
    return std::max({std::abs(a.r - b.r), std::abs(a.g - b.g), std::abs(a.b - b.b)});
}

// The share of the pixels, 0 to 1.
float shareThatDiffers(const Image& a, const Image& b)
{
    constexpr auto tolerance = 1.5f / 255.f;
    auto differing = 0;

    for (auto y = 0; y < imageSize; ++y)
        for (auto x = 0; x < imageSize; ++x)
            differing += largestDifference(a.at(x, y), b.at(x, y)) > tolerance;

    return (float) differing / (float) (imageSize * imageSize);
}

enum class Shadows
{
    off,
    on
};

struct ShadowedView final : eacp::GPU::GPUView
{
    explicit ShadowedView(int samples)
        : meshes(samples)
        , walls(samples, WallColours::plain)
        , paint(samples)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});

        useDefaultLight();

        meshes.add(meshOf({.centre = {},
                           .normal = upwards,
                           .halfWidth = groundHalfWidth,
                           .halfHeight = groundHalfWidth}));
    }

    void useDefaultLight()
    {
        auto light = mattDaylight();
        light.fogDensity = 0.f;
        meshes.setLight(light);
        walls.setLight(light);
        paint.setLight(light);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        constexpr auto aspectRatio = 1.f;

        if (shadows == Shadows::on)
        {
            caster.draw(
                frame,
                {.meshes = meshes.shadowCasters(), .walls = walls.uploadedMeshes()},
                camera,
                aspectRatio,
                towardsSun);
            meshes.setShadow(caster);
            walls.setShadow(caster);
            paint.setShadow(caster);
        }

        {
            const auto viewProjection =
                Mat4::perspectiveReversedZ(aspectRatio, camera.verticalFov, 0.09f)
                * camera.view;
            auto pass = scene.beginPass(frame, {});
            meshes.draw(pass, viewProjection);
            walls.draw(pass, viewProjection);
            paint.draw(pass,
                       viewProjection,
                       camera.eye,
                       {(float) imageSize, (float) imageSize});
        }

        scene.present(frame);
    }

    // Fills the image with what faces `normal` at `target`.
    Image imageFacing(const Vec3& target, const Vec3& normal, float distance = 1.f)
    {
        const auto up = normal.y > 0.5f ? north : upwards;

        camera.eye = target + normal * distance;
        camera.view = Mat4::lookAt(camera.eye, target, up);
        camera.verticalFov = std::numbers::pi_v<float> / 3.f;

        auto image = renderToImage(1.f);
        check(image.isValid());
        return image;
    }

    Color pixelFacing(const Vec3& target, const Vec3& normal, float distance = 1.f)
    {
        return imageFacing(target, normal, distance).at(middle, middle);
    }

    Color groundAt(const Vec3& place) { return pixelFacing(place, upwards); }

    ShadowCaster caster;
    MeshRenderer meshes;
    WallRenderer walls;
    RoadPaintRenderer paint;
    SceneTarget scene;
    EACPModels::SceneCamera camera;
    Shadows shadows = Shadows::on;
};

std::function<void()> onShadowedGpu(void (*body)(ShadowedView&))
{
    return [body]
    {
        if (!eacp::GPU::Device::shared().isValid())
        {
            std::puts("SKIPPED: no GPU");
            return;
        }

        for (auto samples: {1, 4})
        {
            auto view = ShadowedView {samples};
            body(view);
        }
    };
}

bool showsEverywhere(const Image& image, int rgb)
{
    for (auto y = 0; y < imageSize; ++y)
        for (auto x = 0; x < imageSize; ++x)
            if (!shows(image.at(x, y), rgb))
                return false;

    return true;
}
} // namespace

auto tShadowedRows = test("ShadowReceiving/shadeKeepsTheLightOfTheSkyOnly") =
    onShadowedGpu(
        [](ShadowedView& view)
        {
            view.walls.add(towerWalls());
            view.meshes.add(towerRoof());
            check(shows(view.groundAt(besideTheTower), shadowedRoof));
            check(shows(view.groundAt(inTheOpen), sunlitRoof));

            const auto asMesh = [&](const Vec3& foot)
            {
                view.meshes.add(meshOf(plateAt(foot)));
                return view.pixelFacing(plateAt(foot).centre, south);
            };

            check(shows(asMesh(besideTheTower), shadowedWall));
            check(shows(asMesh(inTheOpen), sunlitSouthWall));

            const auto besideThePlate = west * 3.f;
            const auto asWall = [&](const Vec3& foot)
            {
                view.walls.add(wallsOf({plateAt(foot)}));
                return view.pixelFacing(plateAt(foot).centre, south);
            };

            check(shows(asWall(besideTheTower + besideThePlate), shadowedWall));
            check(shows(asWall(inTheOpen + besideThePlate), sunlitSouthWall));
        });

auto tShadowedPaint = test("ShadowReceiving/roadPaintIsShadedLikeTheRoad") =
    onShadowedGpu(
        [](ShadowedView& view)
        {
            view.walls.add(towerWalls());
            view.meshes.add(towerRoof());
            view.paint.add(greyPaintAt(besideTheTower));
            view.paint.add(greyPaintAt(inTheOpen));

            check(shows(view.groundAt(besideTheTower), shadowedRoof));
            check(view.paint.lastDrawn().meshes == 1);
            check(shows(view.groundAt(inTheOpen), sunlitRoof));
            check(view.paint.lastDrawn().meshes == 1);
        });

auto tWallsCast = test("ShadowReceiving/wallsCastWithoutTheirRoof") = onShadowedGpu(
    [](ShadowedView& view)
    {
        check(shows(view.groundAt(besideTheTower), sunlitRoof));

        view.walls.add(towerWalls());
        check(shows(view.groundAt(besideTheTower), shadowedRoof));
        check(shows(view.groundAt(besideTheTower * -1.f), sunlitRoof));
    });

auto tRoofCasts = test("ShadowReceiving/aRoofCastsWithoutItsWalls") = onShadowedGpu(
    [](ShadowedView& view)
    {
        check(shows(view.groundAt(whereTheRoofShades), sunlitRoof));

        view.meshes.add(towerRoof());
        check(shows(view.groundAt(whereTheRoofShades), shadowedRoof));
        check(shows(view.groundAt(besideTheTower), sunlitRoof));
    });

auto tNoCast = test("ShadowReceiving/aMeshAddedWithoutShadowCastsNone") =
    onShadowedGpu(
        [](ShadowedView& view)
        {
            view.meshes.addWithoutShadow(towerRoof());
            check(shows(view.groundAt(whereTheRoofShades), sunlitRoof));
            check(view.meshes.meshCount() == 2);
            check(view.meshes.shadowCasters().size() == 1);
        });

auto tFacingAway =
    test("ShadowReceiving/aWallFacingAwayFromTheSunLooksTheSameWithShadows") =
        onShadowedGpu(
            [](ShadowedView& view)
            {
                view.walls.add(towerWalls());
                view.meshes.add(towerRoof());

                const auto northWall =
                    north * towerHalfWidth + upwards * (towerHeight * 0.5f);

                for (auto shadows: {Shadows::off, Shadows::on})
                {
                    view.shadows = shadows;
                    const auto image = view.imageFacing(northWall, north, 5.f);
                    check(showsEverywhere(image, shadowedWall));
                }
            });

auto tGlassInShade =
    test("ShadowReceiving/shadeTakesTheSunOffFramesButLeavesTheGlass") =
        onShadowedGpu(
            [](ShadowedView& view)
            {
                view.walls.add(glassFrontAt(besideTheTower));

                const auto imageNow = [&]
                {
                    const auto centre = besideTheTower + upwards * 3.5f;
                    return view.imageFacing(centre, south, 3.f);
                };

                const auto sunlit = imageNow();

                auto sunFromBehind = lightAt({}, 0.f);
                sunFromBehind.fogDensity = 0.f;
                sunFromBehind.towardsSun = north;
                view.walls.setLight(sunFromBehind);
                const auto withoutSun = imageNow();

                view.useDefaultLight();
                view.walls.add(towerWalls());
                view.meshes.add(towerRoof());
                const auto shaded = imageNow();

                check(shareThatDiffers(shaded, withoutSun) == 0.f);
                check(shareThatDiffers(shaded, sunlit) > 0.05f);
                check(shareThatDiffers(shaded, sunlit) < 0.5f);
            });

auto tNoAcne = test("ShadowReceiving/sunlitSurfacesDoNotShadeThemselves") =
    onShadowedGpu(
        [](ShadowedView& view)
        {
            view.walls.add(towerWalls());
            view.meshes.add(towerRoof());

            const auto southWall =
                south * towerHalfWidth + upwards * (towerHeight * 0.5f);
            const auto roof = upwards * towerHeight;

            for (auto distance: {1.f, 4.f, 8.f, 15.f})
            {
                check(showsEverywhere(view.imageFacing(southWall, south, distance),
                                      sunlitSouthWall));
                check(showsEverywhere(view.imageFacing(roof, upwards, distance),
                                      sunlitRoof));
            }

            for (auto distance: {2.f, 40.f, 200.f})
                check(showsEverywhere(view.imageFacing(inTheOpen, upwards, distance),
                                      sunlitRoof));
        });
} // namespace ShadowReceivingTests
