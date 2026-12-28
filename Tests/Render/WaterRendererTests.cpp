#include "Offscreen.h"

#include <blendiny/Render/ShadowCaster.h>
#include <blendiny/Render/WaterRenderer.h>

#include <cmath>
#include <cstdlib>

using namespace nano;

namespace WaterRendererTests
{
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
using eacp::Maths::Vec2;

// Odd, so that the centre of the middle pixel is the view direction.
constexpr auto waterImageSize = 65;
constexpr auto waterMiddle = waterImageSize / 2;

constexpr auto waterLevel = -0.42f;
constexpr auto waterReach = 200'000.f;

constexpr auto offTheBattery = Vec3 {-900.f, 3.f, 3600.f};
constexpr auto riverWaves = WaterWaves {};
constexpr auto stillWater =
    WaterWaves {.swell = {.strength = 0.f}, .chop = {.strength = 0.f}};

Mesh levelSquare(const Vec3& centre, float halfWidth)
{
    auto mesh = Mesh {};
    auto corner = [&](float x, float z)
    {
        return mesh.addVertex(centre + Vec3 {x * halfWidth, 0.f, z * halfWidth},
                              upwards,
                              Color::fromRGB(0xff00ff));
    };

    const auto northWest = corner(-1.f, -1.f);
    const auto southWest = corner(-1.f, 1.f);
    const auto southEast = corner(1.f, 1.f);
    const auto northEast = corner(1.f, -1.f);

    mesh.addTriangle(northWest, southWest, southEast);
    mesh.addTriangle(northWest, southEast, northEast);
    return mesh;
}

struct WaterCamera
{
    Mat4 viewProjection() const
    {
        return Mat4::perspectiveReversedZ(1.f, fieldOfView, 0.09f)
               * Mat4::lookAt(eye, eye + direction, up);
    }

    Vec3 rayThrough(int x, int y) const
    {
        const auto halfHeight = std::tan(fieldOfView * 0.5f);
        const auto right = normalize(cross(direction, up));
        const auto above = cross(right, normalize(direction));
        const auto acrossImage =
            ((float) x + 0.5f) / (float) waterImageSize * 2.f - 1.f;
        const auto downImage =
            ((float) y + 0.5f) / (float) waterImageSize * 2.f - 1.f;

        return normalize(direction) + right * (acrossImage * halfHeight)
               - above * (downImage * halfHeight);
    }

    bool seesWaterAt(int x, int y) const { return rayThrough(x, y).y < 0.f; }

    Vec3 surfaceAt(int x, int y) const
    {
        const auto ray = rayThrough(x, y);
        return eye + ray * ((waterLevel - eye.y) / ray.y);
    }

    Vec3 eye = offTheBattery;
    Vec3 direction = north;
    Vec3 up = upwards;
    float fieldOfView = std::numbers::pi_v<float> / 3.f;
};

struct WaterView final : eacp::GPU::GPUView
{
    explicit WaterView(int samples)
        : water(samples)
        , unseenCasters(samples)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) waterImageSize, (float) waterImageSize});
        water.add(levelSquare({0.f, waterLevel, 0.f}, waterReach));
    }

    void castShadows(eacp::GPU::Frame& frame, const Light& light)
    {
        constexpr auto aspectRatio = 1.f;

        auto sceneCamera = EACPModels::SceneCamera {};
        sceneCamera.eye = camera.eye;
        sceneCamera.view =
            Mat4::lookAt(camera.eye, camera.eye + camera.direction, camera.up);
        sceneCamera.verticalFov = camera.fieldOfView;

        shadowCaster.draw(frame,
                          {.meshes = unseenCasters.shadowCasters()},
                          sceneCamera,
                          aspectRatio,
                          light.towardsSun);
        water.setShadow(shadowCaster);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        const auto light = lightAt(camera.eye, camera.eye.y);
        water.setLight(light);

        if (unseenCasters.meshCount() > 0)
            castShadows(frame, light);

        {
            auto pass = scene.beginPass(frame, light.horizon);
            water.draw(pass, camera.viewProjection(), camera.eye);
        }

        scene.present(frame);
    }

    Image imageFrom(const WaterCamera& newCamera)
    {
        camera = newCamera;
        auto image = renderToImage(1.f);
        nano::check(image.isValid());
        return image;
    }

    WaterRenderer water;
    MeshRenderer unseenCasters;
    ShadowCaster shadowCaster;
    SceneTarget scene;
    WaterCamera camera;
};

std::function<void()> onWater(void (*body)(WaterView&))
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
            auto view = WaterView {samples};
            body(view);
        }
    };
}

float smooth(float from, float to, float value)
{
    const auto t = std::clamp((value - from) / (to - from), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

Vec3 blended(const Vec3& from, const Vec3& to, float share)
{
    return from + (to - from) * share;
}

struct ExpectedWaves
{
    Vec2 slope;
    float lostVariance = 0.f;
};

ExpectedWaves expectedFrom(const WindWaves& wind,
                           const Vec2& place,
                           const Vec2& across,
                           const Vec2& down,
                           float time)
{
    constexpr auto octaves = EACPModels::Blocks::windWaveOctaves;
    constexpr auto crestRms = 0.36;

    auto weightSquares = 0.0;

    for (auto i = 0; i < octaves; ++i)
        weightSquares += std::pow(0.66, 2 * i);

    const auto scale = wind.strength / (std::sqrt(weightSquares) * crestRms);
    const auto heading = std::atan2(wind.direction.y, wind.direction.x);

    auto x = (double) place.x;
    auto z = (double) place.y;
    auto slopeX = 0.0;
    auto slopeZ = 0.0;
    auto lost = 0.0;

    for (auto i = 0; i < octaves; ++i)
    {
        const auto turn = 1.25 * (std::fmod(0.5 + i * 0.61803399, 1.0) * 2.0 - 1.0);
        const auto wayX = std::cos(heading + turn);
        const auto wayZ = std::sin(heading + turn);
        const auto number =
            2.0 * std::numbers::pi / wind.longestWave * std::pow(1.47, i);

        const auto phase = (wayX * x + wayZ * z) * number
                           - std::sqrt(number * 9.81) * time + i * 2.399;
        const auto perPixel = (std::abs(wayX * across.x + wayZ * across.y)
                               + std::abs(wayX * down.x + wayZ * down.y))
                              * number;
        const auto drawn = 1.0 - smooth(0.8f, 2.8f, (float) perPixel);
        const auto rise = std::exp(std::sin(phase) - 1.0) * std::cos(phase);
        const auto amount = scale * std::pow(0.66, i);

        slopeX += wayX * rise * amount * drawn;
        slopeZ += wayZ * rise * amount * drawn;
        lost += amount * amount * (1.0 - drawn * drawn);
        x += wayX * rise * 0.35 / number;
        z += wayZ * rise * 0.35 / number;
    }

    return {{(float) slopeX, (float) slopeZ}, (float) (lost * crestRms * crestRms)};
}

float fractionOf(float value)
{
    return value - std::floor(value);
}

float expectedCornerNoise(const Vec3& corner)
{
    auto p = Vec3 {fractionOf(corner.x * 0.1031f),
                   fractionOf(corner.y * 0.1031f),
                   fractionOf(corner.z * 0.1031f)};
    const auto mixed = dot(p, Vec3 {p.y + 33.33f, p.z + 33.33f, p.x + 33.33f});
    p = p + Vec3 {mixed, mixed, mixed};

    return fractionOf((p.x + p.y) * p.z);
}

// Blocks' quickValueNoise().
float expectedNoise(const Vec3& position)
{
    const auto cell = Vec3 {
        std::floor(position.x), std::floor(position.y), std::floor(position.z)};
    const auto local = position - cell;
    auto total = 0.f;

    for (auto corner = 0; corner < 8; ++corner)
    {
        const auto offset = Vec3 {(float) (corner & 1),
                                  (float) ((corner >> 1) & 1),
                                  (float) (corner >> 2)};
        auto weight = 1.f;

        for (auto axis = 0; axis < 3; ++axis)
        {
            const auto eased = smooth(0.f, 1.f, local[axis]);
            weight *= offset[axis] > 0.f ? eased : 1.f - eased;
        }

        total += weight * expectedCornerNoise(cell + offset);
    }

    return total;
}

ExpectedWaves expectedWavesAt(const Vec2& place,
                              const Vec2& across,
                              const Vec2& down,
                              const WaterWaves& waves,
                              float time)
{
    const auto shown = 1.f - smooth(30.f, 110.f, length(across) + length(down));
    const auto gustPlace = Vec3 {place.x / 120.f, time * 0.02f, place.y / 120.f};
    const auto first = shown * (expectedNoise(gustPlace) - 0.5f);
    const auto second =
        shown * (expectedNoise(gustPlace + Vec3 {17.f, 5.f, 31.f}) - 0.5f);

    const auto bent = place + Vec2 {first, second} * 14.f;
    const auto gust = 1.f + 0.7f * first;

    const auto swell = expectedFrom(waves.swell, bent, across, down, time);
    const auto chop = expectedFrom(waves.chop, bent, across, down, time);

    return {(swell.slope + chop.slope) * gust,
            (swell.lostVariance + chop.lostVariance) * gust * gust};
}

Vec3 expectedSky(const Vec3& ray, const Light& light, float eyeHeight)
{
    const auto facingSun = std::clamp(dot(ray, light.towardsSun), 0.f, 1.f);
    const auto halvings = 5.74f + 0.61f * smooth(28.f, 245.f, eyeHeight);
    const auto low = std::exp2(-halvings * std::max(ray.y, 0.f));
    const auto middleSky = 4.f * low * (1.f - low);
    const auto corona = 0.85f * std::pow(facingSun, 3.f);
    const auto glow =
        0.313f * std::pow(facingSun, 19.f) + 1.61f * std::pow(facingSun, 76.f);

    const auto gradient = blended(light.zenith, light.horizon, low)
                          + Vec3 {0.f, 0.009f, 0.034f} * middleSky;

    return blended(
               gradient, light.fogColour, 0.192f * smooth(0.005f, 0.078f, -ray.y))
           + Vec3 {0.154f, 0.145f, 0.143f} * corona
           + Vec3 {1.f, 0.946f, 0.792f} * glow;
}

float expectedGlint(const Vec3& normal,
                    const Vec3& towardsEye,
                    const Vec3& towardsSun,
                    float lostVariance)
{
    const auto alpha = std::sqrt(std::pow(0.232f, 4.f) + 2.f * lostVariance);
    const auto halfway = normalize(towardsEye + towardsSun);
    const auto halfFacing = std::clamp(dot(normal, halfway), 0.f, 1.f);
    const auto sunFacing = std::clamp(dot(normal, towardsSun), 0.f, 1.f);
    const auto eyeFacing = std::clamp(dot(normal, towardsEye), 0.001f, 1.f);

    const auto spread = halfFacing * halfFacing * (alpha * alpha - 1.f) + 1.f;
    const auto lobe = alpha * alpha / (std::numbers::pi_v<float> * spread * spread);
    const auto k = alpha * 0.5f;
    const auto visibility =
        0.25f / ((sunFacing * (1.f - k) + k) * (eyeFacing * (1.f - k) + k));
    const auto fresnel =
        0.021f + 0.92f * std::pow(1.f - dot(halfway, towardsEye), 5.f);

    return fresnel * lobe * visibility * sunFacing;
}

Vec3 expectedRadianceAt(const WaterCamera& camera,
                        int x,
                        int y,
                        const WaterWaves& water,
                        float time,
                        float sunVisibility = 1.f)
{
    const auto light = lightAt(camera.eye, camera.eye.y);
    const auto surface = camera.surfaceAt(x, y);

    // Derivatives come from the block of 2 x 2 pixels around this one.
    const auto pixelStepX = camera.surfaceAt(x | 1, y) - camera.surfaceAt(x & ~1, y);
    const auto pixelStepY = camera.surfaceAt(x, y | 1) - camera.surfaceAt(x, y & ~1);
    const auto waves = expectedWavesAt({surface.x, surface.z},
                                       {pixelStepX.x, pixelStepX.z},
                                       {pixelStepY.x, pixelStepY.z},
                                       water,
                                       time);

    const auto normal = normalize(Vec3 {-waves.slope.x, 1.f, -waves.slope.y});
    const auto toEye = camera.eye - surface;
    const auto e = normalize(toEye);
    const auto facing = std::clamp(dot(normal, e), 0.f, 1.f);
    const auto softened =
        std::clamp(facing + 0.1f * (1.f - smooth(0.015f, 0.31f, e.y))
                       + 0.69f * std::max(e.y - facing, 0.f),
                   0.f,
                   1.f);
    const auto fresnel = 0.022f + 0.68f * std::pow(1.f - softened, 5.f);

    const auto reflected = normal * (2.f * dot(normal, e)) - e;
    const auto reflection = blended({0.014f, 0.024f, 0.039f},
                                    expectedSky(reflected, light, camera.eye.y),
                                    smooth(-0.087f, 0.264f, reflected.y))
                            * 0.841f;
    const auto body =
        Vec3 {0.022f, 0.036f, 0.04f}
        * (0.77f
           + 0.36f * sunVisibility * std::max(dot(normal, light.towardsSun), 0.f));

    const auto glint =
        sunVisibility
        * expectedGlint(normal, e, light.towardsSun, waves.lostVariance);
    const auto river = blended(body, reflection, fresnel)
                       + light.sunColour * (light.sunIntensity * glint);
    const auto merged = 0.56f * smooth(18.f, 117.f, length(toEye))
                        * (1.f - smooth(0.038f, 0.24f, e.y));

    const auto depth = -dot(toEye, normalize(camera.direction));
    const auto haze = 1.f - std::exp(-std::pow(light.fogDensity * depth, 2.f));

    const auto fogged = blended(
        blended(river, {0.053f, 0.086f, 0.123f}, merged), light.fogColour, haze);

    return blended(fogged,
                   expectedSky(e * -1.f, light, camera.eye.y),
                   0.978f * smooth(light.horizonFadeStart, 6440.f, length(toEye)));
}

float encoded(float linear)
{
    const auto clamped = std::clamp(linear, 0.f, 1.f);
    return clamped <= 0.0031308f ? clamped * 12.92f
                                 : 1.055f * std::pow(clamped, 1.f / 2.4f) - 0.055f;
}

// SceneTarget::present().
Color shown(const Vec3& radiance)
{
    const auto exposed = radiance * (1.1f / 0.6f);
    const auto curve = [](float v)
    {
        return (v * (v + 0.0245786f) - 0.000090537f)
               / (v * (v * 0.983729f + 0.432951f) + 0.238081f);
    };

    const auto r = curve(dot(exposed, {0.59719f, 0.35458f, 0.04823f}));
    const auto g = curve(dot(exposed, {0.076f, 0.90834f, 0.01566f}));
    const auto b = curve(dot(exposed, {0.0284f, 0.13383f, 0.83777f}));
    const auto fitted = Vec3 {r, g, b};

    return {encoded(dot(fitted, {1.60475f, -0.53108f, -0.07367f})),
            encoded(dot(fitted, {-0.10208f, 1.10813f, -0.00605f})),
            encoded(dot(fitted, {-0.00327f, -0.07276f, 1.07602f}))};
}

float stepsApart(const Color& a, const Color& b)
{
    return 255.f
           * std::max(
               {std::abs(a.r - b.r), std::abs(a.g - b.g), std::abs(a.b - b.b)});
}

Vec3 rayIntoTheGlint()
{
    const auto sun = lightAt({}, 0.f).towardsSun;
    return {sun.x, -sun.y, sun.z};
}

Vec3 towardsSunAlongTheWater()
{
    const auto sun = lightAt({}, 0.f).towardsSun;
    return normalize(Vec3 {sun.x, 0.f, sun.z});
}
} // namespace

auto tStill = test("Water/stillWaterMatchesTheReference") = onWater(
    [](WaterView& view)
    {
        view.water.setWaves(stillWater);

        for (const auto& direction: {Vec3 {0.f, -1.f, -0.001f},
                                     Vec3 {0.f, -1.f, -1.f},
                                     Vec3 {1.f, -0.3f, 0.f},
                                     Vec3 {0.f, -0.05f, 1.f},
                                     Vec3 {-0.3f, -0.8f, 0.9f},
                                     rayIntoTheGlint()})
        {
            const auto camera = WaterCamera {.direction = normalize(direction)};
            const auto pixel = view.imageFrom(camera).at(waterMiddle, waterMiddle);
            const auto expected = shown(expectedRadianceAt(
                camera, waterMiddle, waterMiddle, stillWater, 0.f));

            check(stepsApart(pixel, expected) < 1.6f);
        }
    });

auto tShaded = test("Water/shadeTakesTheGlintAndKeepsTheReflectedSky") = onWater(
    [](WaterView& view)
    {
        constexpr auto metresToThePlate = 20.f;
        constexpr auto plateHalfWidth = 6.f;

        const auto camera = WaterCamera {.direction = rayIntoTheGlint()};
        const auto middlePixel = [&]
        { return view.imageFrom(camera).at(waterMiddle, waterMiddle); };
        const auto expectedWith = [&](float sunVisibility)
        {
            return shown(expectedRadianceAt(
                camera, waterMiddle, waterMiddle, stillWater, 0.f, sunVisibility));
        };

        view.water.setWaves(stillWater);
        const auto sunlit = middlePixel();

        const auto towardsSun = lightAt(camera.eye, camera.eye.y).towardsSun;
        const auto surface = camera.surfaceAt(waterMiddle, waterMiddle);
        view.unseenCasters.add(
            levelSquare(surface + towardsSun * metresToThePlate, plateHalfWidth));
        const auto shaded = middlePixel();

        check(stepsApart(sunlit, shaded) > 10.f);
        check(stepsApart(sunlit, expectedWith(1.f)) < 1.6f);
        check(stepsApart(shaded, expectedWith(0.f)) < 1.6f);
    });

auto tWavy = test("Water/wavesMatchTheReferenceFromEveryCamera") = onWater(
    [](WaterView& view)
    {
        struct Shot
        {
            WaterCamera camera;
            float time;
        };

        const auto downhill = normalize(Vec3 {0.2f, -0.7f, -0.7f});

        for (const auto& [camera, time]:
             {Shot {{.eye = {0.f, 5.f, 0.f}, .direction = downhill}, 0.f},
              Shot {{.eye = {0.f, 5.f, 0.f}, .direction = downhill}, 100.f},
              Shot {{.eye = {4.f, 7.f, -3.f}, .direction = rayIntoTheGlint()},
                    100.f},
              Shot {{.eye = offTheBattery, .direction = downhill}, 12.5f},
              Shot {{.eye = {-900.f, 100.f, 3600.f}, .direction = downhill}, 12.5f}})
        {
            view.water.setTime(time);
            const auto image = view.imageFrom(camera);
            auto total = 0.f;

            for (auto y = 0; y < waterImageSize; ++y)
                for (auto x = 0; x < waterImageSize; ++x)
                    total += stepsApart(
                        image.at(x, y),
                        shown(expectedRadianceAt(camera, x, y, riverWaves, time)));

            check(total / (float) (waterImageSize * waterImageSize) < 1.5f);
        }
    });

auto tFixed = test("Water/wavesStayInPlaceWhenOnlyTheCameraMoves") = onWater(
    [](WaterView& view)
    {
        constexpr auto shiftInPixels = 9;

        auto camera = WaterCamera {.eye = {-900.f, 60.f, 3600.f},
                                   .direction = downwards,
                                   .up = north,
                                   .fieldOfView = 0.1f};
        const auto metresPerPixel =
            camera.surfaceAt(1, 0).x - camera.surfaceAt(0, 0).x;

        const auto before = view.imageFrom(camera);
        camera.eye.x += metresPerPixel * shiftInPixels;
        const auto after = view.imageFrom(camera);

        auto differenceInTheWorld = 0.f;
        auto differenceOnScreen = 0.f;

        for (auto y = 0; y < waterImageSize; ++y)
            for (auto x = 0; x + shiftInPixels < waterImageSize; ++x)
            {
                differenceInTheWorld +=
                    stepsApart(before.at(x + shiftInPixels, y), after.at(x, y));
                differenceOnScreen += stepsApart(before.at(x, y), after.at(x, y));
            }

        check(differenceOnScreen > 0.f);
        check(differenceInTheWorld < 0.2f * differenceOnScreen);
    });

auto tTime = test("Water/wavesMoveWithTimeAndRepeatForEqualTimes") = onWater(
    [](WaterView& view)
    {
        const auto camera =
            WaterCamera {.direction = normalize(Vec3 {0.f, -0.4f, -1.f})};

        const auto atStart = view.imageFrom(camera);
        view.water.setTime(1.f);
        const auto later = view.imageFrom(camera);
        view.water.setTime(0.f);
        const auto atStartAgain = view.imageFrom(camera);

        check(eacp::Testing::largestDifference(atStart, later) > 10);
        check(eacp::Testing::largestDifference(atStart, atStartAgain) == 0);
    });

auto tHorizon = test("Water/staysDarkAndCalmAtTheHorizon") = onWater(
    [](WaterView& view)
    {
        constexpr auto rowsBelowTheHorizon = 3;
        constexpr auto firstRow = waterMiddle + 1;

        for (auto height: {3.f, 100.f, 800.f})
            for (const auto& direction: {towardsSunAlongTheWater(), north, west})
            {
                const auto camera = WaterCamera {.eye = {-900.f, height, 3600.f},
                                                 .direction = direction};
                const auto light = lightAt(camera.eye, height);
                const auto skyLuminance =
                    shown(expectedSky(direction, light, height)).luminance();

                view.water.setTime(0.f);
                const auto image = view.imageFrom(camera);
                view.water.setTime(0.5f);
                const auto later = view.imageFrom(camera);

                for (auto y = firstRow; y < firstRow + rowsBelowTheHorizon; ++y)
                    for (auto x = 1; x < waterImageSize; ++x)
                    {
                        const auto pixel = image.at(x, y);
                        const auto toSurface = camera.surfaceAt(x, y) - camera.eye;

                        if (length(toSurface) < light.horizonFadeStart)
                            check(pixel.luminance() < 0.92f * skyLuminance);

                        check(stepsApart(pixel, image.at(x - 1, y)) < 6.f);
                        check(stepsApart(pixel, later.at(x, y)) < 6.f);
                    }
            }
    });

auto tCounts = test("Water/onlyWaterInViewIsDrawn") = onWater(
    [](WaterView& view)
    {
        view.water.add({});
        check(view.water.meshCount() == 1);

        view.imageFrom({.direction = downwards, .up = north});
        check(view.water.lastDrawn().triangles == 2);

        view.imageFrom({.direction = upwards, .up = north});
        check(view.water.lastDrawn().meshes == 0);
    });

auto tPondSky = test("Water/pondsReflectTheSkyAndHideItFromAbove") = onWater(
    [](WaterView& view)
    {
        constexpr auto pondReach = 300.f;
        const auto aboveTheRiver = Vec3 {-900.f, waterLevel + 1.f, 3600.f};

        auto pond = levelSquare(aboveTheRiver, pondReach);

        const auto colourWith = [&](float tannin, const Vec3& direction)
        {
            for (auto& vertex: pond.vertices)
                vertex.colour =
                    eacp::GPU::UNorm8x4::fromFloats(tannin, 0.f, 0.f, 1.f);

            auto fresh = WaterView {4};
            fresh.water.addPond(pond);
            return fresh.imageFrom({.direction = normalize(direction), .up = north})
                .at(waterMiddle, waterMiddle);
        };

        const auto clear = colourWith(0.04f, downwards);
        const auto brown = colourWith(0.98f, downwards);
        const auto sky = colourWith(0.04f, {-1.f, -0.12f, 0.f});
        const auto skyInBrown = colourWith(0.98f, {-1.f, -0.12f, 0.f});

        check(clear.b > clear.r);
        check(brown.b < brown.g);
        check(sky.b > sky.r);
        check(sky.luminance() > 1.5f * clear.luminance());
        check(stepsApart(sky, skyInBrown) < 0.5f * stepsApart(clear, brown));

        view.water.addPond(pond);
        check(view.water.meshCount() == 2);
        view.imageFrom({.direction = downwards, .up = north});
        check(view.water.lastDrawn().meshes == 2);
        check(view.water.lastDrawn().triangles == 4);
    });
} // namespace WaterRendererTests
