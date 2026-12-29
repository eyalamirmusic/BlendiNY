#include "Offscreen.h"
#include "SkyPhotos.h"

#include <blendiny/Render/RoadPaintRenderer.h>
#include <blendiny/Render/RoofDetailRenderer.h>
#include <blendiny/Render/SkyDome.h>
#include <blendiny/Render/TreeRenderer.h>
#include <blendiny/Render/WallRenderer.h>
#include <blendiny/Render/WaterRenderer.h>

#include <array>

using namespace nano;

namespace HorizonFadeTests
{
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
enum class Surface
{
    Ground,
    Wall,
    Tree,
    Parapet,
    RoadPaint,
    Water
};

constexpr auto allSurfaces = std::array {Surface::Ground,
                                         Surface::Wall,
                                         Surface::Tree,
                                         Surface::Parapet,
                                         Surface::RoadPaint,
                                         Surface::Water};
constexpr auto mattSurfaces = std::array {Surface::Ground,
                                          Surface::Wall,
                                          Surface::Tree,
                                          Surface::Parapet,
                                          Surface::RoadPaint};
constexpr auto standingSurfaces =
    std::array {Surface::Ground, Surface::Wall, Surface::Tree, Surface::Parapet};

// Far from the origin, so that a ray from there would find another sky.
constexpr auto highOverTheHarbour = Vec3 {-3000.f, 600.f, 8000.f};

constexpr auto justBelowTheHorizon = Vec3 {0.f, -0.06f, -1.f};
constexpr auto wellAboveTheHorizon = Vec3 {0.f, 0.3f, -1.f};

constexpr auto halfWidth = 800.f;
constexpr auto darkGrey = 0x202020;

struct Distances
{
    float beforeTheFade = 3000.f;
    float insideTheFade = 6000.f;
    float pastTheFade = 8000.f;
};

// Parapets and road paint are gone before the city's own fade starts, so they
// are tested with a nearer one.
constexpr auto nearFadeStart = 200.f;
constexpr auto nearFadeEnd = 350.f;

constexpr bool needsNearFade(Surface surface)
{
    return surface == Surface::Parapet || surface == Surface::RoadPaint;
}

constexpr Distances distancesFor(Surface surface)
{
    if (needsNearFade(surface))
        return {
            .beforeTheFade = 150.f, .insideTheFade = 275.f, .pastTheFade = 400.f};

    return {};
}

RoofDetails parapetFacingSouthAt(const Vec3& centre)
{
    constexpr auto height = 1.f;
    constexpr auto halfLength = 50.f;
    const auto grey = Color::fromRGB(darkGrey);

    auto details = RoofDetails {};
    details.openParapets.add({.from = {centre.x - halfLength, centre.z},
                              .to = {centre.x + halfLength, centre.z},
                              .roofHeight = centre.y - height * 0.5f,
                              .colourAndHeight = eacp::GPU::UNorm8x4::fromFloats(
                                  grey.r, grey.g, grey.b, height)});
    return details;
}

RoadPaintMesh roadPaintAt(const Vec3& centre)
{
    using namespace eacp::GPU;

    constexpr auto halfSize = roadPaintReach;
    const auto grey = Color::fromRGB(darkGrey);
    auto mesh = RoadPaintMesh {};

    mesh.add({.centre = centre,
              .direction = {0.f, -1.f},
              .length = 2.f * halfSize,
              .width = 2.f * halfSize,
              .colour = UNorm8x4::fromFloats(grey.r, grey.g, grey.b, 1.f)},
             upwards,
             {{{-halfSize, -halfSize, centre.y},
               {halfSize, -halfSize, centre.y},
               {halfSize, halfSize, centre.y},
               {-halfSize, halfSize, centre.y}}});

    return mesh;
}

TreeForm darkBoxForm()
{
    auto form = TreeForm {};
    const auto box = boxAt({}, 1.f, Color::white());

    for (auto* detail: {&form.nearTemplate, &form.farTemplate})
    {
        for (const auto& vertex: box.vertices)
            detail->addVertex(
                vertex.position, unpackedNormal(vertex.normal), 1.f, true);

        detail->indices = box.indices;
    }

    return form;
}

WallMesh wallFacingSouthAt(const Vec3& centre)
{
    auto mesh = WallMesh {};
    mesh.buildings.add(BuildingRecord {});
    mesh.walls.add(WallRecord {.width = 2.f * halfWidth,
                               .floorY = centre.y - halfWidth,
                               .rise = 2.f * halfWidth});

    for (auto [x, y]: {std::pair {-1.f, -1.f}, {1.f, -1.f}, {1.f, 1.f}, {-1.f, 1.f}})
    {
        const auto position = centre + Vec3 {x * halfWidth, y * halfWidth, 0.f};
        mesh.vertices.add(
            {position, (x + 1.f) * halfWidth, packedNormal(south), {0u}});
        mesh.bounds.include(position);
    }

    mesh.indices.add({0u, 1u, 2u, 0u, 2u, 3u});
    return mesh;
}

Mesh seaBelow(const Vec3& eye)
{
    constexpr auto reach = 200'000.f;

    auto mesh = Mesh {};
    const auto corner = [&](float x, float z)
    {
        return mesh.addVertex(
            {eye.x + x * reach, 0.f, eye.z + z * reach}, upwards, Color::white());
    };

    const auto northWest = corner(-1.f, -1.f);
    const auto southWest = corner(-1.f, 1.f);
    const auto southEast = corner(1.f, 1.f);
    const auto northEast = corner(1.f, -1.f);

    mesh.addTriangle(northWest, southWest, southEast);
    mesh.addTriangle(northWest, southEast, northEast);
    return mesh;
}

// One surface that fills a narrow view, and the sky.
struct HorizonView final : eacp::GPU::GPUView
{
    HorizonView(int samples, Surface surfaceToShow)
        : surface(surfaceToShow)
        , ground(samples)
        , walls(samples, WallColours::plain)
        , trees(samples, std::array {darkBoxForm()})
        , roofDetails(samples)
        , roadPaint(samples)
        , water(samples)
        , dome(samples, cloudlessPhoto())
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});
        water.add(seaBelow(highOverTheHarbour));

        if (needsNearFade(surface))
        {
            light.horizonFadeStart = nearFadeStart;
            light.horizonFadeEnd = nearFadeEnd;
        }
    }

    void placeAt(const Vec3& centre)
    {
        if (surface == Surface::Ground)
            ground.add(boxAt(centre, halfWidth, Color::fromRGB(darkGrey)));

        if (surface == Surface::Parapet)
            roofDetails.add(parapetFacingSouthAt(centre));

        if (surface == Surface::RoadPaint)
        {
            constexpr auto halfRoad = 100.f;
            ground.add(boxAt(centre - upwards * halfRoad, halfRoad, Color::black()));
            roadPaint.add(roadPaintAt(centre));
        }

        if (surface == Surface::Wall)
            walls.add(wallFacingSouthAt(centre));

        if (surface == Surface::Tree)
        {
            const auto tree = TreeInstance {
                .position = centre, .scale = {halfWidth, halfWidth, halfWidth}};
            trees.setTiles(std::array {std::as_bytes(std::span {&tree, 1})});
        }
    }

    void render(eacp::GPU::Frame& frame) override
    {
        dome.setLight(light);

        {
            auto pass = scene.beginPass(frame, light.horizon);

            if (showsSurface)
                drawSurface(pass);

            dome.draw(pass, viewProjection);
        }

        scene.present(frame);
    }

    void drawSurface(eacp::GPU::RenderPass& pass)
    {
        ground.setLight(light);
        walls.setLight(light);
        trees.setLight(light);
        roofDetails.setLight(light);
        roofDetails.setEye(light.eye);
        roadPaint.setLight(light);
        water.setLight(light);

        if (surface == Surface::Ground || surface == Surface::RoadPaint)
            ground.draw(pass, viewProjection);

        if (surface == Surface::RoadPaint)
            roadPaint.draw(pass,
                           viewProjection,
                           light.eye,
                           {(float) imageSize, (float) imageSize});

        if (surface == Surface::Parapet)
            roofDetails.draw(pass, viewProjection);

        if (surface == Surface::Wall)
            walls.draw(pass, viewProjection);

        if (surface == Surface::Tree)
            trees.draw(pass, viewProjection, light.eye);

        if (surface == Surface::Water)
            water.draw(pass, viewProjection, light.eye);
    }

    Image imageLooking(const Vec3& direction)
    {
        return imageTowards(direction, direction);
    }

    // The part of the camera's picture around `direction`, enlarged.
    Image imageTowards(const Vec3& direction, const Vec3& cameraDirection)
    {
        constexpr auto nearDistance = 0.09f;
        const auto narrowView = needsNearFade(surface) ? 0.0015f : 0.035f;

        const auto view =
            Mat4::lookAt(light.eye, light.eye + cameraDirection, upwards);
        const auto inCamera = transformDirection(view, direction);

        auto projection = Mat4::perspectiveReversedZ(1.f, narrowView, nearDistance);
        projection.at(2, 0) = -projection.at(0, 0) * inCamera.x / inCamera.z;
        projection.at(2, 1) = -projection.at(1, 1) * inCamera.y / inCamera.z;
        viewProjection = projection * view;

        auto image = renderToImage(1.f);
        check(image.isValid());
        return image;
    }

    Image skyLooking(const Vec3& direction)
    {
        showsSurface = false;
        auto image = imageLooking(direction);
        showsSurface = true;
        return image;
    }

    Light light = lightAt(highOverTheHarbour, highOverTheHarbour.y);
    Surface surface;
    bool showsSurface = true;
    MeshRenderer ground;
    WallRenderer walls;
    TreeRenderer trees;
    RoofDetailRenderer roofDetails;
    RoadPaintRenderer roadPaint;
    WaterRenderer water;
    SkyDome dome;
    SceneTarget scene;
    Mat4 viewProjection;
};

std::function<void()> withSampleCounts(void (*body)(int samples))
{
    return [body]
    {
        if (!eacp::GPU::Device::shared().isValid())
        {
            std::puts("SKIPPED: no GPU");
            return;
        }

        for (auto samples: {1, 4})
            body(samples);
    };
}

int stepsFromTheSky(Surface surface, int samples, const Vec3& way, float distance)
{
    const auto direction = normalize(way);
    auto view = HorizonView {samples, surface};
    view.placeAt(highOverTheHarbour + direction * distance);

    return eacp::Testing::largestDifference(view.imageLooking(direction),
                                            view.skyLooking(direction));
}
} // namespace

auto tFarSurfaces = test("HorizonFade/farSurfacesMatchTheSkyBehindThem") =
    withSampleCounts(
        [](int samples)
        {
            for (auto surface: allSurfaces)
                check(stepsFromTheSky(surface,
                                      samples,
                                      justBelowTheHorizon,
                                      distancesFor(surface).pastTheFade)
                      <= 2);
        });

auto tFarTowers = test("HorizonFade/farTowersMatchTheHigherSkyBehindThem") =
    withSampleCounts(
        [](int samples)
        {
            for (auto surface: standingSurfaces)
                check(stepsFromTheSky(surface,
                                      samples,
                                      wellAboveTheHorizon,
                                      distancesFor(surface).pastTheFade)
                      <= 2);
        });

auto tHalfway = test("HorizonFade/surfacesStillShowBeforeTheFade") =
    withSampleCounts(
        [](int samples)
        {
            for (auto surface: mattSurfaces)
                check(stepsFromTheSky(surface,
                                      samples,
                                      justBelowTheHorizon,
                                      distancesFor(surface).beforeTheFade)
                      > 20);
        });

auto tTurning = test("HorizonFade/staysTheSameWhenTheCameraTurns") =
    withSampleCounts(
        [](int samples)
        {
            for (auto surface: mattSurfaces)
            {
                const auto direction = normalize(justBelowTheHorizon);
                auto view = HorizonView {samples, surface};
                view.light.fogDensity = 0.f;
                view.placeAt(highOverTheHarbour
                             + direction * distancesFor(surface).insideTheFade);

                const auto ahead = view.imageLooking(direction);

                for (const auto& turned: {Vec3 {0.6f, 0.f, -1.f},
                                          Vec3 {-0.6f, 0.f, -1.f},
                                          Vec3 {0.f, -0.6f, -1.f}})
                    check(eacp::Testing::largestDifference(
                              ahead, view.imageTowards(direction, turned))
                          <= 2);

                view.light.horizonFadeStart = 0.99f * view.light.horizonFadeEnd;
                check(eacp::Testing::largestDifference(ahead,
                                                       view.imageLooking(direction))
                      > 10);
            }
        });

auto tNear = test("HorizonFade/leavesNearSurfacesAlone") = withSampleCounts(
    [](int samples)
    {
        constexpr auto steeplyDown = Vec3 {0.f, -0.3f, -1.f};

        for (auto surface: allSurfaces)
        {
            const auto direction = normalize(steeplyDown);
            auto view = HorizonView {samples, surface};
            view.placeAt(highOverTheHarbour
                         + direction * distancesFor(surface).beforeTheFade);

            const auto faded = view.imageLooking(direction);
            view.light.horizonFadeStart = 0.99f * view.light.horizonFadeEnd;
            const auto unfaded = view.imageLooking(direction);

            check(eacp::Testing::largestDifference(faded, unfaded) == 0);
        }
    });
} // namespace HorizonFadeTests
