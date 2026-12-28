#include "ColourResponseReference.h"
#include "FloatView.h"
#include "Offscreen.h"
#include "SkyExposureReference.h"

#include <blendiny/Render/SkyExposure.h>

#include <cmath>

using namespace nano;

namespace SkyExposureTests
{
using namespace RenderTests;

using blendiny::Render::BakedLight;
using blendiny::Render::BakedLightLevels;
using blendiny::Render::BakedMapLevels;
using blendiny::Render::FadingBakedLight;
using blendiny::Render::Lens;
using blendiny::Render::Light;
using blendiny::Render::lightAt;
using blendiny::Render::ShownBakedLight;
using blendiny::Render::SkyExposure;
using EACPModels::SceneCamera;

constexpr auto nearFloat = 0.002f;
constexpr auto nearShare = 0.01f;

struct Place
{
    Vec3 position;
    float hiddenSky = 0.f;
    float hiddenSkyline = 0.f;
    float openingToSun = 0.f;
};

constexpr auto midtownStreet = Vec3 {114.219f, 20.32f, -6311.719f};
constexpr auto centralPark = Vec3 {-1034.f, 30.f, -7208.f};

// Lens.md, section 7, "Baked files".
constexpr Place places[] = {
    {{0.f, 1.5f, 0.f}, 0.298f, 0.550f, 0.043f},
    {{0.f, 1.5f, -60.f}, 0.452f, 0.705f, -0.016f},
    {midtownStreet, 0.555f, 0.645f, 0.171f},
    {{-172.656f, 19.54f, -6337.031f}, 0.359f, 0.534f, 0.129f},
    {centralPark, 0.f, 0.f, 0.f},
};

struct Sample
{
    Vec3 radiance;
    float normalHeight = 0.f;
    float hiddenSky = 0.f;
    float hiddenSkyline = 0.f;
    Vec3 bounced;
    Vec3 result;
};

constexpr auto bouncedFromWalls = Vec3 {0.03f, 0.025f, 0.02f};
constexpr auto shadowedStreet = Vec3 {0.1008f, 0.1339f, 0.1862f};
constexpr auto shadedWall = Vec3 {0.1225f, 0.1224f, 0.1333f};

// The same section, "3.5 and 3.6 applied".
constexpr Sample samples[] = {
    {shadowedStreet, 1.f, 0.f, 0.f, {}, {0.1033f, 0.1501f, 0.2259f}},
    {shadowedStreet, 1.f, 0.45f, 0.70f, {}, {0.0818f, 0.1135f, 0.1618f}},
    {shadowedStreet,
     1.f,
     0.45f,
     0.70f,
     bouncedFromWalls,
     {0.0951f, 0.1284f, 0.1784f}},
    {shadedWall, 0.f, 0.45f, 0.70f, {}, {0.0840f, 0.0845f, 0.0905f}},
    {shadedWall, 0.f, 0.45f, 0.70f, bouncedFromWalls, {0.0956f, 0.0939f, 0.0985f}},
};

const BakedLightLevels& embeddedLevels()
{
    static const auto levels = BakedLightLevels::embedded();
    return levels;
}

bool isClose(float found, float expected, float tolerance)
{
    return std::abs(found - expected) < tolerance;
}

bool isClose(const Vec3& found, const Vec3& expected, float tolerance)
{
    return nearlyEqual(found, expected, tolerance);
}

LitSurface surfaceIn(const Sample& sample)
{
    return {.radiance = sample.radiance,
            .depth = 20.f,
            .normalHeight = sample.normalHeight};
}

auto tPlaces = test("SkyExposure/referenceMatchesTheTableOfPlaces") = []
{
    for (const auto& place: places)
    {
        const auto found =
            expectedEnclosure(embeddedLevels().roofHeights, place.position, upwards);

        check(isClose(found.hiddenSky, place.hiddenSky, nearShare));
        check(isClose(found.hiddenSkyline, place.hiddenSkyline, nearShare));
        check(isClose(found.openingToSun, place.openingToSun, nearShare));
    }
};

auto tSamples = test("SkyExposure/referenceMatchesTheTableOfColours") = []
{
    for (const auto& sample: samples)
    {
        const auto found =
            expectedLightWithin({sample.hiddenSky, sample.hiddenSkyline},
                                surfaceIn(sample),
                                sample.bounced,
                                0.f);

        check(isClose(found, sample.result, nearFloat));
    }
};

enum class Output
{
    enclosure,
    lightWithin,
    exposed
};

template <Output output>
struct ExposureShader final : EACPModels::Blocks::ComposedProgram
{
    ExposureShader() { compile(); }

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override
    {
        EACP_GPU_FIELDS(visitor,
                        radiance,
                        position,
                        normal,
                        flatness,
                        givenShares,
                        indoors,
                        bounced)
        sky.visit(visitor);
    }

    void define() override
    {
        using namespace eacp::GPU;
        using EACPModels::Blocks::FullscreenCornerVertex;

        auto corner = vertexInput(&FullscreenCornerVertex::position);
        setPosition(float4(corner, 0.f, 1.f));

        if constexpr (output == Output::enclosure)
        {
            auto found = sky.enclosureOf(sky.inWorld(position, normal));
            setFragment(float4(found.hiddenSky,
                               found.hiddenSkyline,
                               found.openingToSun,
                               found.indoors));
        }
        else if constexpr (output == Output::lightWithin)
        {
            auto lit = sky.lightWithin(
                {givenShares.x(), givenShares.y(), givenShares.z(), indoors},
                {radiance, -position.z(), normal.y(), flatness},
                bounced);
            setFragment(float4(lit, 1.f));
        }
        else
        {
            auto lit = sky.exposed(*this, radiance, position, {normal, flatness});
            setFragment(float4(lit, 1.f));
        }
    }

    eacp::GPU::Uniform<eacp::GPU::Float3> radiance;
    eacp::GPU::Uniform<eacp::GPU::Float3> position;
    eacp::GPU::Uniform<eacp::GPU::Float3> normal;
    eacp::GPU::Uniform<eacp::GPU::Float> flatness;

    // The first three of an Enclosure.
    eacp::GPU::Uniform<eacp::GPU::Float3> givenShares;
    eacp::GPU::Uniform<eacp::GPU::Float> indoors;
    eacp::GPU::Uniform<eacp::GPU::Float3> bounced;

    SkyExposure sky;
};

// Sees the place straight ahead from a slanted direction.
SceneCamera cameraSeeing(const Vec3& place, float depth)
{
    const auto direction = normalize(Vec3 {0.5f, -0.3f, 0.7f});
    auto camera = SceneCamera {};
    camera.nearPlane = 0.09f;
    camera.verticalFov = std::numbers::pi_v<float> / 3.f;
    camera.eye = place - direction * depth;
    camera.view = Mat4::lookAt(camera.eye, place, upwards);

    return camera;
}

template <typename Shader>
void lookAtSurface(Shader& shader,
                   const ShownBakedLight& light,
                   const Vec3& place,
                   const Vec3& normal,
                   float depth)
{
    const auto camera = cameraSeeing(place, depth);

    shader.position = Vec3 {0.f, 0.f, -depth};
    shader.normal = transformDirection(camera.view, normal);
    shader.flatness = 1.f;
    shader.sky.set(light, camera, lightAt({}, 0.f));
}

auto tShaderPlaces = test("SkyExposure/shaderFindsTheRoofs") = whereThereIsAGpu(
    []
    {
        const auto light = BakedLight {embeddedLevels()};
        auto view = FloatView<ExposureShader<Output::enclosure>> {1};

        for (const auto& place: places)
            for (const auto& normal:
                 {upwards, north, west, normalize(Vec3 {0.4f, -0.6f, 0.5f})})
            {
                lookAtSurface(
                    view.shader, {&light, 1.f}, place.position, normal, 20.f);

                const auto found = view.texels()[0];
                const auto expected = expectedEnclosure(
                    embeddedLevels().roofHeights, place.position, normal);

                check(isClose(found.colour,
                              {expected.hiddenSky,
                               expected.hiddenSkyline,
                               expected.openingToSun},
                              nearShare));
                check(isClose(found.alpha, expected.indoors, nearShare));
            }
    });

auto tShaderColours = test("SkyExposure/shaderMatchesTheReference") =
    whereThereIsAGpu(
        []
        {
            auto view = FloatView<ExposureShader<Output::lightWithin>> {1};
            auto& shader = view.shader;

            auto lightWithin = [&](const ExpectedEnclosure& enclosure,
                                   const LitSurface& surface,
                                   const Vec3& bounced,
                                   const Light& light)
            {
                shader.bounced = bounced;
                shader.radiance = surface.radiance;
                shader.position = Vec3 {0.f, 0.f, -surface.depth};
                shader.normal = Vec3 {0.f, surface.normalHeight, 0.f};
                shader.flatness = surface.flatness;
                shader.givenShares = Vec3 {enclosure.hiddenSky,
                                           enclosure.hiddenSkyline,
                                           enclosure.openingToSun};
                shader.indoors = enclosure.indoors;
                shader.sky.set({}, cameraSeeing({}, 1.f), light);

                return view.texels()[0].colour;
            };

            for (const auto& sample: samples)
                check(isClose(lightWithin({sample.hiddenSky, sample.hiddenSkyline},
                                          surfaceIn(sample),
                                          sample.bounced,
                                          lightAt({}, 0.f)),
                              sample.result,
                              nearFloat));

            for (auto height: {1.7f, 120.f})
                for (auto depth: {1.8f, 14.f, 60.f, 250.f, 450.f})
                    for (auto normalHeight: {1.f, 0.3f, 0.f, -0.8f})
                        for (const auto& enclosure:
                             {ExpectedEnclosure {0.f, 0.f, 0.f, 0.f},
                              ExpectedEnclosure {0.6f, 0.8f, 0.3f, 0.f},
                              ExpectedEnclosure {0.9f, 0.95f, -0.1f, 0.7f}})
                            for (const auto& radiance: {Vec3 {0.01f, 0.02f, 0.03f},
                                                        Vec3 {0.4f, 0.25f, 0.1f},
                                                        Vec3 {1.6f, 1.3f, 0.9f}})
                            {
                                const auto light = lightAt({}, height);
                                const auto surface =
                                    LitSurface {.radiance = radiance,
                                                .depth = depth,
                                                .normalHeight = normalHeight,
                                                .flatness = 0.6f};

                                for (const auto& bounced:
                                     {Vec3 {}, bouncedFromWalls})
                                    check(isClose(
                                        lightWithin(
                                            enclosure, surface, bounced, light),
                                        expectedLightWithin(enclosure,
                                                            surface,
                                                            bounced,
                                                            light.aloft),
                                        nearFloat));
                            }
        });

auto tShare = test("SkyExposure/appearsWithItsShareAndEndsWithDistance") =
    whereThereIsAGpu(
        []
        {
            const auto light = BakedLight {embeddedLevels()};
            auto view = FloatView<ExposureShader<Output::exposed>> {1};
            view.shader.radiance = shadowedStreet;

            auto exposed = [&](const ShownBakedLight& shown, float depth)
            {
                lookAtSurface(view.shader, shown, midtownStreet, upwards, depth);
                return view.texels()[0].colour;
            };

            const auto full = exposed({&light, 1.f}, 20.f);
            const auto half = exposed({&light, 0.5f}, 20.f);

            const auto expected = expectedLightWithin(
                expectedEnclosure(
                    embeddedLevels().roofHeights, midtownStreet, upwards),
                {.radiance = shadowedStreet, .depth = 20.f, .normalHeight = 1.f},
                expectedBouncedLight(
                    embeddedLevels().bouncedLight, midtownStreet, upwards),
                0.f);

            check(isClose(full, expected, nearFloat));
            check(!isClose(full, shadowedStreet, 5.f * nearFloat));
            check(isClose(half, (full + shadowedStreet) * 0.5f, 1e-4f));
            check(isClose(exposed({&light, 0.f}, 20.f), shadowedStreet, 1e-6f));
            check(isClose(exposed({}, 20.f), shadowedStreet, 1e-6f));
            check(isClose(exposed({&light, 1.f}, 499.f), shadowedStreet, 1e-4f));
            check(isClose(exposed({&light, 1.f}, 501.f), shadowedStreet, 1e-6f));
        });

auto tFading = test("FadingBakedLight/appearsWithoutAJump") = whereThereIsAGpu(
    []
    {
        auto fading = FadingBakedLight {};
        fading.advance(10.f);
        check(fading.shown().light == nullptr);
        check(fading.shown().share == 0.f);

        fading.start(embeddedLevels());
        check(fading.shown().light != nullptr);
        check(fading.shown().share == 0.f);

        constexpr auto frameSeconds = 1.f / 60.f;
        auto last = 0.f;

        for (auto time = 0.f; time < FadingBakedLight::fadeSeconds;
             time += frameSeconds)
        {
            fading.advance(frameSeconds);
            const auto share = fading.shown().share;
            check(share >= last);
            check(share - last < 0.02f);
            last = share;
        }

        fading.finish();
        check(fading.shown().share == 1.f);
    });

// The ground at a place of the city, in shade and seen from above it.
struct GroundView final : eacp::GPU::GPUView
{
    explicit GroundView(int sampleCount, const Vec3& place)
        : renderer(sampleCount)
        , scene(sampleCount, Lens::on)
    {
        constexpr auto eyeHeight = 20.f;
        constexpr auto halfSize = 40.f;

        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});

        camera.nearPlane = 0.09f;
        camera.verticalFov = std::numbers::pi_v<float> / 3.f;
        camera.eye = place + upwards * eyeHeight;
        camera.view = Mat4::lookAt(camera.eye, place, north);

        auto shade = withoutAir(mattDaylight());
        shade.sunIntensity = 0.f;
        shade.hemisphereIntensity = std::numbers::pi_v<float>;
        shade.skyColour = shadowedStreet;
        shade.groundColour = shadowedStreet;
        renderer.setLight(shade);

        auto mesh = Mesh {};
        addBoxFace(mesh,
                   place - upwards * halfSize,
                   halfSize,
                   upwards,
                   {1.f, 0.f, 0.f},
                   Color::white());
        renderer.add(mesh);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        const auto projection =
            Mat4::perspectiveReversedZ(1.f, camera.verticalFov, camera.nearPlane);

        {
            auto pass = scene.beginPass(frame, {});
            renderer.draw(pass, projection * camera.view);
        }

        scene.present(frame, camera, mattDaylight(), shown);
    }

    float brightnessWith(const ShownBakedLight& light)
    {
        shown = light;
        const auto image = renderToImage(1.f);
        check(image.isValid());
        const auto pixel = image.at(middle, middle);
        return luminanceOf({pixel.r, pixel.g, pixel.b});
    }

    MeshRenderer renderer;
    SceneTarget scene;
    SceneCamera camera;
    ShownBakedLight shown;
};

auto tLens = test("SkyExposure/darkensStreetsAndNotParks") = whereThereIsAGpu(
    []
    {
        const auto light = BakedLight {embeddedLevels()};
        auto levels = embeddedLevels();
        std::ranges::fill(levels.bouncedLight.chain.levels[0], std::uint8_t {0});
        const auto withoutBouncedLight = BakedLight {levels};

        for (auto sampleCount: {1, 4})
        {
            auto street = GroundView {sampleCount, midtownStreet};
            auto park = GroundView {sampleCount, centralPark};
            const auto darkened = street.brightnessWith({&withoutBouncedLight, 1.f});

            check(darkened < 0.95f * street.brightnessWith({}));
            check(street.brightnessWith({&light, 1.f}) > 1.05f * darkened);
            check(park.brightnessWith({&light, 1.f}) >= park.brightnessWith({}));
        }
    });
} // namespace SkyExposureTests
