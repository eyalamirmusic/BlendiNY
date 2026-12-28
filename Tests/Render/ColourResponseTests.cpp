#include "ColourResponseReference.h"
#include "FloatView.h"
#include "Offscreen.h"

#include <blendiny/Render/SceneRadiance.h>

#include <EACPModelsBlocks/Program/FullscreenTriangle.h>

#include <algorithm>
#include <cmath>

using namespace nano;

namespace ColourResponseTests
{
using namespace RenderTests;

using blendiny::Render::ColourResponse;
using blendiny::Render::Lens;
using blendiny::Render::Light;
using blendiny::Render::lightAt;
using EACPModels::SceneCamera;

struct Row
{
    Vec3 radiance;
    float depth = 0.f;
    float normalHeight = 0.f;
    Vec3 afterLocalContrast;
    Vec3 response;
    int shown = 0;
};

constexpr auto skyDepth = 6800.f;

// Lens.md, section 7. The local contrast of the last row is not listed there.
constexpr Row rows[] = {{{0.6500f, 0.6084f, 0.5794f},
                         20.f,
                         1.f,
                         {0.6586f, 0.6055f, 0.5586f},
                         {0.7676f, 0.6373f, 0.5285f},
                         0xddd6ce},
                        {{0.6500f, 0.6084f, 0.5794f},
                         300.f,
                         1.f,
                         {0.6586f, 0.6055f, 0.5586f},
                         {0.7520f, 0.6326f, 0.5335f},
                         0xdcd5ce},
                        {{0.1008f, 0.1339f, 0.1862f},
                         20.f,
                         1.f,
                         {0.1217f, 0.1635f, 0.2331f},
                         {0.1143f, 0.1608f, 0.2332f},
                         0x687e97},
                        {{0.1225f, 0.1224f, 0.1333f},
                         20.f,
                         0.f,
                         {0.1449f, 0.1514f, 0.1737f},
                         {0.1647f, 0.1762f, 0.2032f},
                         0x80858e},
                        {{0.18f, 0.18f, 0.18f},
                         20.f,
                         0.f,
                         {0.2019f, 0.2087f, 0.2189f},
                         {0.2288f, 0.2379f, 0.2476f},
                         0x989b9d},
                        {{0.05f, 0.09f, 0.03f},
                         20.f,
                         0.f,
                         {0.0688f, 0.1170f, 0.0541f},
                         {0.0994f, 0.1326f, 0.0671f},
                         0x5e6f49},
                        {{0.2560f, 0.2958f, 0.3373f},
                         skyDepth,
                         0.f,
                         {},
                         {0.3200f, 0.3589f, 0.3859f},
                         0xb0b7bb}};

SeenPixel seenIn(const Row& row)
{
    return {.radiance = row.radiance,
            .nearbyBrightness = uniformBrightness(row.radiance),
            .depth = row.depth,
            .ray = north,
            .normal = row.normalHeight > 0.5f ? upwards : south};
}

bool isNear(const Vec3& found, const Vec3& expected, float tolerance)
{
    return nearlyEqual(found, expected, tolerance);
}

auto tTable = test("ColourResponse/referenceMatchesTheTable") = []
{
    const auto light = lightAt({}, 0.f);

    for (const auto& row: rows)
    {
        const auto seen = seenIn(row);

        if (row.depth < skyDepth)
            check(isNear(
                expectedLocalContrast(seen, light), row.afterLocalContrast, 0.002f));

        check(isNear(expectedResponse(seen, light), row.response, 0.002f));
    }
};

struct ResponseShader final : EACPModels::Blocks::ComposedProgram
{
    ResponseShader() { compile(); }

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override
    {
        EACP_GPU_FIELDS(
            visitor, radiance, nearbyBrightness, glow, position, normal, flatness)
        response.visit(visitor);
    }

    void define() override
    {
        using namespace eacp::GPU;
        using EACPModels::Blocks::FullscreenCornerVertex;

        auto corner = vertexInput(&FullscreenCornerVertex::position);
        setPosition(float4(corner, 0.f, 1.f));

        auto graded = response.respondTo(
            radiance, {nearbyBrightness, glow}, position, {normal, flatness});
        setFragment(float4(graded, 1.f));
    }

    eacp::GPU::Uniform<eacp::GPU::Float3> radiance;
    eacp::GPU::Uniform<eacp::GPU::Float> nearbyBrightness;
    eacp::GPU::Uniform<eacp::GPU::Float3> glow;
    eacp::GPU::Uniform<eacp::GPU::Float3> position;
    eacp::GPU::Uniform<eacp::GPU::Float3> normal;
    eacp::GPU::Uniform<eacp::GPU::Float> flatness;
    ColourResponse response;
};

// Measures the light around each pixel of a picture of stored radiance.
struct MeterShader final : EACPModels::Blocks::ComposedProgram
{
    MeterShader() { compile(); }

    void define() override
    {
        using namespace eacp::GPU;
        using EACPModels::Blocks::FullscreenCornerVertex;

        auto corner = vertexInput(&FullscreenCornerVertex::position);
        setPosition(float4(corner, 0.f, 1.f));

        auto nearby =
            blendiny::Render::lightNear(scene, fragmentCoordinate().xy(), imageSize);
        setFragment(float4(nearby.glow, nearby.brightness));
    }

    eacp::GPU::Uniform<eacp::GPU::Texture2D> scene;
    eacp::GPU::Uniform<eacp::GPU::Float2> imageSize;

    EACP_SHADER(scene, imageSize)
};

SceneCamera cameraLooking(const Vec3& direction)
{
    auto camera = SceneCamera {};
    camera.nearPlane = 0.09f;
    camera.verticalFov = std::numbers::pi_v<float> / 3.f;
    camera.view =
        Mat4::lookAt({}, direction, std::abs(direction.y) > 0.9f ? north : upwards);

    return camera;
}

auto tShader = test("ColourResponse/shaderMatchesTheReference") = whereThereIsAGpu(
    []
    {
        auto view = FloatView<ResponseShader> {1};
        auto& shader = view.shader;
        const auto towardsSun = lightAt({}, 0.f).towardsSun;
        const auto belowTheSun = normalize(Vec3 {towardsSun.x, 0.1f, towardsSun.z});

        auto respondTo = [&](const SeenPixel& seen, const Light& light)
        {
            const auto camera = cameraLooking(seen.ray);

            shader.radiance = seen.radiance;
            shader.nearbyBrightness = seen.nearbyBrightness;
            shader.glow = seen.glow;
            shader.position = Vec3 {0.f, 0.f, -seen.depth};
            shader.normal = transformDirection(camera.view, seen.normal);
            shader.flatness = seen.flatness;
            shader.response.set(light, camera);

            return view.texels()[0].colour;
        };

        for (const auto& row: rows)
            check(isNear(
                respondTo(seenIn(row), lightAt({}, 0.f)), row.response, 0.002f));

        for (auto height: {1.7f, 120.f, 600.f})
            for (const auto& ray:
                 {north, belowTheSun, towardsSun, normalize(Vec3 {1.f, -0.5f, 0.f})})
                for (auto depth: {1.8f, 14.f, 250.f, 1200.f, 3000.f})
                    for (const auto& radiance: {Vec3 {0.02f, 0.03f, 0.05f},
                                                Vec3 {0.2f, 0.32f, 0.12f},
                                                Vec3 {1.6f, 1.3f, 0.9f}})
                    {
                        const auto light = lightAt({}, height);
                        const auto seen =
                            SeenPixel {.radiance = radiance,
                                       .nearbyBrightness = 0.45f,
                                       .glow = {4.f, 3.f, 1.5f},
                                       .depth = depth,
                                       .ray = ray,
                                       .normal = normalize(Vec3 {0.3f, 0.7f, 0.4f}),
                                       .flatness = 0.6f};

                        check(isNear(respondTo(seen, light),
                                     expectedResponse(seen, light),
                                     0.002f));
                    }
    });

// Grey where x is at least half the width, and black before that.
eacp::GPU::Texture halfGrey(int width)
{
    auto pixels = eacp::Vector<std::uint32_t> {};

    for (auto x = 0; x < width; ++x)
        pixels.add(x < width / 2 ? 0xff000000u : 0xff7f7f7fu);

    return eacp::GPU::Device::shared().makeTexture({.width = width, .height = 1},
                                                   pixels.data());
}

auto tMeter = test("LightMeter/reachesTwentyNinePixels") = whereThereIsAGpu(
    []
    {
        constexpr auto width = 128;
        constexpr auto reach = 31;
        constexpr auto numPlaces = 24.f;
        constexpr auto mostGlow = 3.f;

        auto view = FloatView<MeterShader> {width};
        const auto picture = halfGrey(width);
        view.shader.scene = picture;
        view.shader.imageSize = {(float) width, 1.f};

        const auto stored = Vec3 {1.f, 1.f, 1.f} * (127.f / 255.f);
        const auto radiance =
            stored / (1.f - blendiny::Render::sceneExposure * stored.x);
        const auto brightness = uniformBrightness(radiance);
        const auto texels = view.texels();

        for (auto x: {0, width / 2 - 1 - reach})
        {
            check(texels[x].alpha == 0.f);
            check(texels[x].colour == Vec3 {});
        }

        for (auto x: {width / 2 + reach, width - 1})
        {
            const auto& found = texels[x];
            check(std::abs(found.alpha - brightness) < 0.001f);
            check(isNear(
                found.colour, Vec3 {1.f, 1.f, 1.f} * (numPlaces * mostGlow), 0.01f));
        }

        for (auto x: {width / 2 - 1, width / 2})
        {
            check(texels[x].alpha > 0.3f * brightness);
            check(texels[x].alpha < 0.7f * brightness);
        }
    });

// A surface of one radiance fills the view, straight ahead.
struct FlatView final : eacp::GPU::GPUView
{
    FlatView(int samples, const Row& row)
        : renderer(samples)
        , scene(samples, Lens::on)
        , camera(cameraLooking(row.normalHeight > 0.5f ? downwards : north))
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});

        if (row.depth == skyDepth)
        {
            background = row.radiance;
            return;
        }

        auto glowing = withoutAir(mattDaylight());
        glowing.sunIntensity = 0.f;
        glowing.hemisphereIntensity = std::numbers::pi_v<float>;
        glowing.skyColour = row.radiance;
        glowing.groundColour = row.radiance;
        renderer.setLight(glowing);

        const auto ahead = row.normalHeight > 0.5f ? downwards : north;
        const auto halfSize = 2.f * row.depth;
        auto mesh = Mesh {};
        addBoxFace(mesh,
                   ahead * (row.depth + halfSize),
                   halfSize,
                   ahead * -1.f,
                   {1.f, 0.f, 0.f},
                   Color::white());
        renderer.add(mesh);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        const auto projection =
            Mat4::perspectiveReversedZ(1.f, camera.verticalFov, camera.nearPlane);

        {
            auto pass = scene.beginPass(frame, background);
            renderer.draw(pass, projection * camera.view);
        }

        scene.present(frame, camera, mattDaylight());
    }

    MeshRenderer renderer;
    SceneTarget scene;
    SceneCamera camera;
    Vec3 background;
};

Vec3 meanAround(const Image& image, int centreX, int centreY)
{
    constexpr auto reach = 4;
    auto sum = Vec3 {};

    for (auto y = centreY - reach; y < centreY + reach; ++y)
        for (auto x = centreX - reach; x < centreX + reach; ++x)
        {
            const auto pixel = image.at(x, y);
            sum += Vec3 {pixel.r, pixel.g, pixel.b};
        }

    return sum / (float) (4 * reach * reach);
}

auto tLens = test("LensShader/showsTheTable") = whereThereIsAGpu(
    []
    {
        constexpr auto twoSteps = 2.f / 255.f;

        for (auto samples: {1, 4})
            for (const auto& row: rows)
            {
                auto view = FlatView {samples, row};
                const auto image = view.renderToImage(1.f);
                check(image.isValid());

                const auto expected = Vec3 {(float) (row.shown >> 16),
                                            (float) ((row.shown >> 8) & 0xff),
                                            (float) (row.shown & 0xff)}
                                      / 255.f;
                const auto shown = meanAround(image, middle, middle);

                check(isNear(shown, expected, twoSteps));

                const auto inCorner = meanAround(image, 4, 4);
                check(luminanceOf(inCorner) < luminanceOf(shown) - twoSteps);
            }
    });
} // namespace ColourResponseTests
