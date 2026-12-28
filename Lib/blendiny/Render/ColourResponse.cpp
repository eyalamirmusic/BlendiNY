#include "ColourResponse.h"

#include "LensCurves.h"

#include <EACPModelsBlocks/Program/ShaderHelpers.h>

namespace blendiny::Render
{
using namespace eacp::GPU;
using EACPModels::Blocks::luminanceOf;

// How a pixel is seen.
struct ColourResponse::View
{
    // In metres along the view axis.
    Float depth;

    // The y of the unit ray to it, in the world.
    Float rayHeight;

    // The cosine to the sun, and its fourth power.
    Float facingSun;
    Float glare;

    // The y of the surface's normal, in the world.
    Float normalHeight;

    Float flatness;
};

namespace
{
template <typename Amount>
Float3 saturated(const Float3& colour, const Amount& amount)
{
    auto grey = luminanceOf(colour);
    return grey + (colour - grey) * amount;
}

Float strongerGreen(const Float3& colour)
{
    return colour.y() - max(colour.x(), colour.z());
}

// As NearbyLight::brightness, of one place.
Float brightnessOf(const Float3& radiance)
{
    auto luminance = max(luminanceOf(radiance), 0.f);
    return luminance / (luminance + 0.205f);
}

Float3 withLocalContrast(const Float3& radiance,
                         const NearbyLight& nearby,
                         const Float& ownBrightness)
{
    constexpr auto warm = Vec3 {1.028f, 1.005f, 0.97f};
    constexpr auto cool = Vec3 {0.975f, 1.007f, 1.055f};
    constexpr auto shadeLift = Vec3 {0.004f, 0.006f, 0.009f};

    auto luminance = luminanceOf(radiance);
    auto shade = outside(0.074f, 0.52f, luminance);
    auto middle =
        between(0.014f, 0.086f, luminance) * outside(0.48f, 1.29f, luminance);
    auto foliage =
        clamp(strongerGreen(radiance) / (0.07f + max(luminance, 0.f)), 0.f, 0.27f);

    auto adaptation = clamp(0.49f * (0.438f - nearby.brightness), -0.082f, 0.164f);
    auto contour =
        clamp(0.29f * (ownBrightness - nearby.brightness), -0.114f, 0.095f);
    auto gain = 1.015f + 0.061f * middle + 0.068f * shade + adaptation + contour;

    auto tinted = saturated(radiance, 0.928f) * blended(warm, cool, shade)
                  + scaled(shadeLift, shade);

    return tinted * gain + float3(0.095f * luminance * foliage, 0.f, 0.f);
}

Float3
    balanced(const Float3& radiance, const NearbyLight& nearby, const Float& depth)
{
    constexpr auto coolBalance = Vec3 {0.895f, 1.f, 1.065f};
    constexpr auto warmBalance = Vec3 {1.062f, 1.002f, 0.916f};
    constexpr auto shadeLift = Vec3 {0.0007f, 0.001f, 0.0016f};

    auto onStreet = streetShare(depth);
    auto luminance = max(luminanceOf(radiance), 0.f);
    auto warmth =
        clamp((radiance.x() - radiance.z()) / (0.056f + luminance), 0.f, 1.f);
    auto leaf = clamp(strongerGreen(radiance) / (0.041f + luminance), 0.f, 0.38f);
    auto sunlit = smoothstep(
        0.046f + 0.028f * onStreet, 0.387f + 0.103f * onStreet, luminance);
    auto shade = outside(0.007f, 0.129f, luminance);

    auto balanceShare =
        (1.f - 0.84f * between(0.68f, 2.32f, luminance)) * (1.f - 0.32f * warmth);
    auto colour =
        radiance * mix(1.f, blended(coolBalance, warmBalance, sunlit), balanceShare);
    auto leafLight = leaf * luminance;
    colour = colour + scaled({0.386f, -0.141f, 0.f}, leafLight);
    colour = saturated(colour, 1.081f - 0.131f * warmth - 0.199f * leaf);

    auto density = 0.825f + 0.270f * (1.f - shade) + 0.063f * sunlit;
    auto exposure = clamp(0.151f * (0.57f - nearby.brightness), -0.072f, 0.092f);
    colour =
        colour * (mix(density, 0.966f, between(0.59f, 1.56f, luminance)) + exposure);

    auto excess = max(luminance - 0.81f, 0.f);
    auto shoulder = 0.77f * excess * excess / ((excess + 0.78f) * (excess + 1.42f));

    return colour * (1.f - onStreet * shoulder) + scaled(shadeLift, shade)
           + 0.0011f * nearby.glow;
}
} // namespace

void ColourResponse::visit(ShaderVisitor& visitor)
{
    visitor("responseUpwards", upwards);
    visitor("responseTowardsSun", towardsSun);
    visitor("responseAirColour", airColour);
    visitor("responseAirColourInGlare", airColourInGlare);
    visitor("responseAloft", aloft);
}

void ColourResponse::set(const Light& light, const EACPModels::SceneCamera& camera)
{
    constexpr auto corona = Vec3 {0.154f, 0.145f, 0.143f};

    upwards = transformDirection(camera.view, Vec3 {0.f, 1.f, 0.f});
    towardsSun = transformDirection(camera.view, light.towardsSun);
    airColour = 1.49f * light.fogColour;
    airColourInGlare = light.horizon + corona;
    aloft = light.aloft;
}

ColourResponse::View ColourResponse::viewOf(const Float3& position,
                                            const SurfaceFacing& facing) const
{
    auto ray = normalize(position);
    auto facingSun = max(dot(ray, towardsSun), 0.f);

    return {.depth = -position.z(),
            .rayHeight = dot(ray, upwards),
            .facingSun = facingSun,
            .glare = facingSun * facingSun * facingSun * facingSun,
            .normalHeight = dot(facing.normal, upwards),
            .flatness = facing.flatness};
}

Float3 ColourResponse::adaptedToOpenSky(const Float3& radiance,
                                        const View& view) const
{
    auto openness =
        between(6.f, 39.f, view.depth) * outside(890.f, 3870.f, view.depth);

    return radiance * (1.f - 0.329f * aloft * openness);
}

Float3 ColourResponse::throughOpenAir(const Float3& radiance, const View& view) const
{
    auto depth = view.depth;
    auto thickness = (1.f - 0.67f * aloft) * outside(1700.f, 3750.f, depth)
                     * between(8.f, 28.f, depth) * depth / (depth + 288.f);
    auto towardsGlare = view.facingSun * view.facingSun * view.facingSun;
    auto air = mix(airColour, airColourInGlare, towardsGlare);

    return mix(radiance,
               air,
               (0.047f + 0.061f * view.glare) * thickness
                   * outside(0.11f, 0.68f, view.rayHeight));
}

Float3 ColourResponse::throughStreetAir(const Float3& radiance,
                                        const View& view) const
{
    constexpr auto shadeBleed = Vec3 {0.92f, 0.947f, 1.03f};
    constexpr auto shadeWarmth = Vec3 {0.061f, 0.032f, -0.004f};
    constexpr auto shadeLoss = Vec3 {0.0025f, 0.0028f, 0.0034f};
    constexpr auto groundLoss = Vec3 {0.21f, 0.19f, 0.18f};
    constexpr auto coolAir = Vec3 {0.433f, 0.592f, 0.717f};
    constexpr auto warmAir = Vec3 {0.848f, 0.811f, 0.753f};

    auto depth = view.depth;
    auto luminance = max(luminanceOf(radiance), 0.f);
    auto shade = outside(0.037f, 0.24f, luminance);
    auto belowWhite = outside(0.32f, 0.98f, luminance);
    auto aboveBlack = between(0.006f, 0.049f, luminance);

    auto ground = view.flatness * between(0.52f, 0.9f, view.normalHeight);
    auto wall = view.flatness * (1.f - abs(view.normalHeight));

    auto sunlitGround = ground * aboveBlack * (1.f - shade) * belowWhite;
    auto warmShare = (0.76f * view.flatness + 0.24f) * shade * belowWhite;
    auto wash = float3(0.974f - groundLoss.x * sunlitGround,
                       0.968f - groundLoss.y * sunlitGround,
                       0.98f - groundLoss.z * sunlitGround)
                + scaled(shadeWarmth, warmShare);

    auto hue = clamp(radiance / max(luminance, 0.01f), 0.03f, 2.22f);
    auto bleed = (0.013f * shade + 0.011f * view.glare)
                 * (0.32f + 0.28f * wall * shade) * belowWhite * aboveBlack;
    auto local = radiance * wash + scaled(shadeBleed, bleed) * mix(1.f, hue, 0.74f)
                 - min(0.28f * radiance, scaled(shadeLoss, shade));

    auto scattering = outside(0.19f, 0.64f, view.rayHeight)
                      * between(7.f, 56.f, depth) * depth / (depth + 210.f)
                      * (0.022f + 0.052f * view.glare)
                      * (1.f - 0.74f * between(0.125f, 0.62f, luminance));
    auto share =
        (1.f - aloft) * between(0.96f, 2.84f, depth) * outside(232.f, 620.f, depth);

    return mix(radiance,
               mix(local, blended(coolAir, warmAir, view.glare), scattering),
               share);
}

Float3 ColourResponse::onFilm(const Float3& radiance,
                              const NearbyLight& nearby,
                              const Float& ownBrightness,
                              const View& view) const
{
    constexpr auto shadeTint = Vec3 {1.112f, 1.041f, 0.983f};
    constexpr auto sunlitTint = Vec3 {1.088f, 1.041f, 1.008f};
    constexpr auto shadeLift = Vec3 {0.0022f, 0.0017f, 0.0018f};
    constexpr auto reflectedLift = Vec3 {0.014f, 0.012f, 0.011f};
    constexpr auto coolHaze = Vec3 {0.413f, 0.503f, 0.649f};
    constexpr auto warmHaze = Vec3 {0.846f, 0.712f, 0.544f};

    auto depth = view.depth;
    auto exposed = max(radiance, 0.f);
    auto luminance = luminanceOf(exposed);
    auto shade = outside(0.026f, 0.29f, luminance);
    auto reflected = clamp(nearby.brightness - ownBrightness, 0.f, 0.6f);
    auto distantAir = between(9.f, 55.f, depth) * depth / (depth + 215.f)
                      * outside(0.29f, 0.9f, view.rayHeight);
    auto haze = distantAir * (0.030f + 0.041f * view.glare) * mix(1.f, 0.71f, aloft);

    auto film =
        exposed * blended(shadeTint, sunlitTint, between(0.087f, 0.605f, luminance))
        + scaled(shadeLift, shade) + scaled(reflectedLift, shade * reflected)
        + 0.00094f * nearby.glow * (0.62f + 0.38f * shade);
    film = mix(film, blended(coolHaze, warmHaze, view.glare), haze);
    film = saturated(film, 0.981f - 0.036f * shade - 0.051f * distantAir);

    auto share = (1.f - 0.61f * aloft) * between(1.13f, 3.58f, depth)
                 * outside(2120.f, 5580.f, depth);

    return mix(radiance, film, share);
}

Float3 ColourResponse::respondTo(const Float3& radiance,
                                 const NearbyLight& nearby,
                                 const Float3& position,
                                 const SurfaceFacing& facing) const
{
    auto view = viewOf(position, facing);
    auto haloShare = 0.0048f - 0.00154f * streetShare(view.depth);
    auto colour = adaptedToOpenSky(radiance, view) + haloShare * nearby.glow;
    auto ownBrightness = brightnessOf(colour);

    colour = withLocalContrast(colour, nearby, ownBrightness);
    colour = throughOpenAir(colour, view);
    colour = balanced(colour, nearby, view.depth);
    colour = throughStreetAir(colour, view);

    return onFilm(colour, nearby, ownBrightness, view);
}
} // namespace blendiny::Render
