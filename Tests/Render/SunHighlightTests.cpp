#include "Offscreen.h"

#include <blendiny/Render/GroundCover.h>

#include <EACPModelsBlocks/Program/FullscreenTriangle.h>

#include <array>
#include <cmath>

using namespace nano;

namespace SunHighlightTests
{
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
constexpr auto pi = std::numbers::pi_v<float>;

const auto towardsSun = lightAt({}, 0.f).towardsSun;

struct Glance
{
    Vec3 normal;
    Vec3 towardsEye;
};

float squareOf(float value)
{
    return value * value;
}

// The Cook-Torrance quotient, with Smith's shadowing written by its slopes.
float expectedShare(const Glance& glance, float roughness)
{
    const auto alphaSquared = std::pow(roughness, 4.f);
    const auto halfway = normalize(towardsSun + glance.towardsEye);
    const auto facingSun = dot(glance.normal, towardsSun);
    const auto facingEye = dot(glance.normal, glance.towardsEye);
    const auto facingHalfway = dot(glance.normal, halfway);

    const auto shadowing = [&](float facing)
    {
        const auto slopeSquared = 1.f / squareOf(facing) - 1.f;
        return 0.5f * (std::sqrt(1.f + alphaSquared * slopeSquared) - 1.f);
    };

    const auto distribution =
        alphaSquared
        / (pi * squareOf(squareOf(facingHalfway) * (alphaSquared - 1.f) + 1.f));
    const auto geometry = 1.f / (1.f + shadowing(facingSun) + shadowing(facingEye));
    const auto fresnel =
        0.04f + 0.96f * std::pow(1.f - dot(glance.towardsEye, halfway), 5.f);

    return distribution * geometry * fresnel / (4.f * facingSun * facingEye);
}

float expectedHighlight(const Glance& glance, float roughness)
{
    return dot(glance.normal, towardsSun) * expectedShare(glance, roughness);
}

// Of a grey, through the exposure, the ACES curve and the sRGB encoding.
float displayed(float radiance)
{
    const auto x = radiance * 1.1f / 0.6f;
    const auto curve = (x * (x + 0.0245786f) - 0.000090537f)
                       / (x * (0.983729f * x + 0.432951f) + 0.238081f);
    const auto linear = std::clamp(curve, 0.f, 1.f);

    return linear <= 0.0031308f ? 12.92f * linear
                                : 1.055f * std::pow(linear, 1.f / 2.4f) - 0.055f;
}

bool showsGrey(const Color& pixel, float radiance, float steps = 1.f)
{
    const auto expected = displayed(radiance);
    return eacp::Testing::isNearColor(
        pixel, {expected, expected, expected}, (steps + 0.5f) / 255.f);
}

Light whiteSun(float intensity)
{
    auto light = withoutAir(lightAt({}, 0.f));
    light.sunColour = {1.f, 1.f, 1.f};
    light.sunIntensity = intensity;
    return light;
}

// Fills the image with the highlight on one spot, which bends sideways around the
// middle of the image.
struct HighlightShader final : EACPModels::Blocks::ComposedProgram
{
    HighlightShader() { compile(); }

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override
    {
        EACP_GPU_FIELDS(
            visitor, place, normal, bendPerPixel, roughness, sunVisibility)
        light.visit(visitor);
    }

    void define() override
    {
        using namespace eacp::GPU;
        using EACPModels::Blocks::FullscreenCornerVertex;

        auto corner = vertexInput(&FullscreenCornerVertex::position);
        setPosition(float4(corner, 0.f, 1.f));

        auto fromMiddle = fragmentCoordinate().x() - ((float) middle + 0.5f);
        auto bent = normalize(normal + float3(fromMiddle * bendPerPixel, 0.f, 0.f));
        const Float3& spot = place;
        auto highlight = light.sunHighlight(bent, spot, roughness, sunVisibility);

        setFragment(float4(light.throughAir(highlight, spot, constant(0.f)), 1.f));
    }

    eacp::GPU::Uniform<eacp::GPU::Float3> place;
    eacp::GPU::Uniform<eacp::GPU::Float3> normal;
    eacp::GPU::Uniform<eacp::GPU::Float> bendPerPixel;
    eacp::GPU::Uniform<eacp::GPU::Float> roughness;
    eacp::GPU::Uniform<eacp::GPU::Float> sunVisibility;
    LightUniforms light;
};

struct HighlightView final : eacp::GPU::GPUView
{
    explicit HighlightView(int samples)
        : scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});

        auto descriptor = eacp::GPU::RenderPipelineDescriptor {};
        descriptor.colorFormat = eacp::GPU::pixelFormatFor(SceneTarget::format);
        descriptor.sampleCount = samples;
        descriptor.depth = true;
        descriptor.depthCompare = eacp::GPU::DepthCompare::Always;

        shader.setVertices(EACPModels::Blocks::fullscreenCorners);
        shader.prepare(descriptor);
        shader.bendPerPixel = 0.f;
        shader.sunVisibility = 1.f;
    }

    void render(eacp::GPU::Frame& frame) override
    {
        {
            auto pass = scene.beginPass(frame, {});
            pass.draw(shader);
        }

        scene.present(frame);
    }

    Color highlightAt(const Glance& glance, float roughness, const Light& sunlight)
    {
        const auto place = Vec3 {120.f, 35.f, -80.f};

        auto light = sunlight;
        light.eye = place + glance.towardsEye * 30.f;
        shader.light.set(light);
        shader.place = place;
        shader.normal = glance.normal;
        shader.roughness = roughness;

        auto image = renderToImage(1.f);
        check(image.isValid());
        return image.at(middle, middle);
    }

    HighlightShader shader;
    SceneTarget scene;
};

std::function<void()> onSpot(void (*body)(HighlightView&))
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
            auto view = HighlightView {samples};
            body(view);
        }
    };
}

Vec3 mirrored(const Vec3& direction, const Vec3& normal)
{
    return normal * (2.f * dot(direction, normal)) - direction;
}

// Seen at `elevation`, turned by `turn` from the side where the sun is mirrored.
Glance roofSeenFrom(float elevation, float turn)
{
    const auto awayFromSun = normalize(Vec3 {-towardsSun.x, 0.f, -towardsSun.z});
    const auto aside = cross(upwards, awayFromSun);
    const auto level = awayFromSun * std::cos(turn) + aside * std::sin(turn);

    return {upwards, level * std::cos(elevation) + upwards * std::sin(elevation)};
}

eacp::Vector<Glance> variousGlances()
{
    const auto leaning = normalize(Vec3 {-0.4f, 1.f, 0.2f});

    return {{upwards, upwards},
            {upwards, mirrored(towardsSun, upwards)},
            {upwards, towardsSun},
            roofSeenFrom(0.1f, 0.f),
            roofSeenFrom(0.1f, pi * 0.6f),
            {south, mirrored(towardsSun, south)},
            {south, normalize(Vec3 {0.9f, -0.1f, 0.3f})},
            {leaning, mirrored(towardsSun, leaning)},
            {leaning, normalize(Vec3 {-0.6f, 0.2f, -0.1f})}};
}
} // namespace

auto tReference = test("SunHighlight/matchesTheReferenceFromEveryAngle") = onSpot(
    [](HighlightView& view)
    {
        for (const auto& glance: variousGlances())
            for (auto roughness: {0.2f, 0.4f, 0.66f, 0.81f, 0.92f, 1.f})
                for (auto radiance: {0.1f, 0.5f})
                {
                    const auto intensity =
                        radiance / expectedHighlight(glance, roughness);

                    check(showsGrey(
                        view.highlightAt(glance, roughness, whiteSun(intensity)),
                        radiance));
                }
    });

auto tBent = test("SunHighlight/spreadsWhereTheSurfaceBends") = onSpot(
    [](HighlightView& view)
    {
        constexpr auto bend = 0.1f;
        constexpr auto roughness = 0.5f;
        constexpr auto radiance = 0.3f;

        const auto glance = Glance {upwards, mirrored(towardsSun, upwards)};
        const auto nextNormal = normalize(Vec3 {bend, 1.f, 0.f});
        const auto intensity =
            radiance / expectedHighlight(glance, roughness + nextNormal.x);

        view.shader.bendPerPixel = bend;
        check(showsGrey(view.highlightAt(glance, roughness, whiteSun(intensity)),
                        radiance));
    });

auto tOnlySun = test("SunHighlight/needsTheSunAndCanBeTurnedOff") = onSpot(
    [](HighlightView& view)
    {
        constexpr auto roughness = 0.8f;
        const auto roof = Glance {upwards, mirrored(towardsSun, upwards)};
        const auto shadedWall = Glance {north, north};

        auto light = whiteSun(100.f);
        check(!isUntouched(view.highlightAt(roof, roughness, light)));
        check(isUntouched(view.highlightAt(shadedWall, roughness, light)));

        light.highlightStrength = 0.f;
        check(isUntouched(view.highlightAt(roof, roughness, light)));

        light.highlightStrength = 1.f;
        view.shader.sunVisibility = 0.f;
        check(isUntouched(view.highlightAt(roof, roughness, light)));
    });

auto tCovers = test("SunHighlight/everyGroundCoverHasItsOwnRoughness") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto radiance = 0.5f;
        constexpr auto distance = 10.f;
        const auto glance = roofSeenFrom(0.3f, 0.f);
        const auto eye = glance.towardsEye * distance;

        auto show = [&](GroundCover cover, float intensity)
        {
            constexpr auto halfSize = 5.f;
            auto ground = OffscreenView {view.scene.sampleCount()};
            ground.renderer.add(
                boxAt(downwards * halfSize, halfSize, covered({}, cover)));

            auto light = whiteSun(intensity);
            light.eye = eye;
            ground.renderer.setLight(light);
            return ground.imageLooking(glance.towardsEye * -1.f, eye)
                .at(middle, middle);
        };

        for (auto cover: {GroundCover::Asphalt,
                          GroundCover::Flags,
                          GroundCover::Land,
                          GroundCover::Park,
                          GroundCover::Trail,
                          GroundCover::Stone,
                          GroundCover::Playing,
                          GroundCover::Turf,
                          GroundCover::Sand,
                          GroundCover::Rail,
                          GroundCover::Curb,
                          GroundCover::KerbTopAlongX,
                          GroundCover::KerbTopAlongZ,
                          GroundCover::GutterAtKerb,
                          GroundCover::GutterAtFarSide,
                          GroundCover::None})
        {
            const auto intensity =
                radiance / expectedHighlight(glance, roughnessOf(cover));
            check(showsGrey(show(cover, intensity), radiance, 2.f));
        }

        check(isUntouched(show(GroundCover::Water, 100.f)));
    });

auto tRoofs = test("SunHighlight/roofsBrightenOnlyTowardsTheMirroredSun") = onSpot(
    [](HighlightView& view)
    {
        constexpr auto roughness = roughnessOf(GroundCover::None);
        constexpr auto lowEye = 0.35f;
        const auto light = whiteSun(20.f);

        auto brightnessAt = [&](float turn)
        {
            return view.highlightAt(roofSeenFrom(lowEye, turn), roughness, light)
                .luminance();
        };

        const auto mirroring = brightnessAt(0.f);
        auto before = mirroring;

        for (auto turn: {0.6f, 1.2f, 1.8f, 2.4f})
        {
            const auto brightness = brightnessAt(turn);
            check(brightness < before);
            check(std::abs(brightness - brightnessAt(-turn)) < 0.01f);
            before = brightness;
        }

        check(brightnessAt(pi) < 0.6f * mirroring);
    });
} // namespace SunHighlightTests
