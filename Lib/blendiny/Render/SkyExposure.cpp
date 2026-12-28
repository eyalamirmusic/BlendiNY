#include "SkyExposure.h"

#include "LensCurves.h"

#include <EACPModelsBlocks/Program/ShaderHelpers.h>

#include <cmath>
#include <numbers>
#include <utility>

namespace blendiny::Render
{
using namespace eacp::GPU;
using eacp::Maths::Vec2;
using EACPModels::Blocks::luminanceOf;

// What is seen of the city from a surface towards one side, times how much that side
// matters to it.
struct SkyExposure::Outlook
{
    Outlook operator+(const Outlook& other) const
    {
        return {weight + other.weight,
                hiddenSky + other.hiddenSky,
                hiddenSkyline + other.hiddenSkyline,
                openingToSun + other.openingToSun,
                closeWalls + other.closeWalls};
    }

    Float weight;
    Float hiddenSky;
    Float hiddenSkyline;
    Float openingToSun;

    // Counts sides, whatever they matter.
    Float closeWalls;
};

namespace
{
constexpr auto numSides = 8;

Vec2 sideAt(int index)
{
    constexpr auto first = Vec2 {0.93185f, 0.36236f};
    const auto turn = (float) index * std::numbers::pi_v<float> / 4.f;
    const auto cosine = std::cos(turn);
    const auto sine = std::sin(turn);

    return {cosine * first.x - sine * first.y, sine * first.x + cosine * first.y};
}

BakedMapTexture flatGround()
{
    auto map = World::BakedMap {.grid = {.columns = 1, .rows = 1, .cellSize = 1.f}};
    map.texels.add(std::uint8_t {0});

    return BakedMapTexture {BakedMapLevels {std::move(map)}};
}

Float shadeOf(const Float& luminance)
{
    return outside(0.1f, 0.84f, luminance);
}

Float streetFill(const Enclosure& enclosure, const SeenLight& seen)
{
    auto luminance = luminanceOf(seen.radiance);

    return streetShare(seen.depth) * shadeOf(luminance)
           * between(0.023f, 0.145f, luminance) * (1.f - 0.76f * enclosure.indoors);
}

Float3 underHiddenSky(const Enclosure& enclosure, const SeenLight& seen)
{
    constexpr auto skylight = Vec3 {0.435f, 0.52f, 0.64f};
    constexpr auto masonryGlow = Vec3 {0.00302f, 0.00216f, 0.0016f};
    constexpr auto revealLoss = Vec3 {0.088f, 0.018f, -0.045f};
    constexpr auto undersideLoss = Vec3 {0.095f, 0.137f, 0.187f};

    auto shade = shadeOf(luminanceOf(seen.radiance));
    auto strength = 0.64f * outside(160.f, SkyExposure::farthestDepth, seen.depth)
                    * (1.f - 0.84f * enclosure.indoors);
    auto hidden = enclosure.hiddenSky * strength;
    auto loss = hidden * (0.224f + 0.65f * shade);
    auto dimmed =
        seen.radiance * (1.f - scaled(skylight, loss)) + scaled(masonryGlow, hidden);

    auto underside = between(0.05f, 0.89f, -seen.normalHeight);

    return dimmed
           * (1.f
              - streetFill(enclosure, seen)
                    * (blended(revealLoss, undersideLoss, underside)
                       + 0.143f * enclosure.hiddenSky));
}

// What a surface looks like stands in for how much light it reflects.
Float3 reflectedOnwards(const Float3& arriving,
                        const Enclosure& enclosure,
                        const SeenLight& seen)
{
    constexpr auto brightestReflector = 0.56f;

    auto shade = shadeOf(luminanceOf(seen.radiance));
    auto gain = (0.67f + 4.84f * shade) * outside(142.f, 330.f, seen.depth)
                * (1.f - enclosure.indoors)
                * (1.f - 0.19f * streetFill(enclosure, seen));

    return min(seen.radiance, brightestReflector) * arriving * gain;
}
} // namespace

SkyExposure::SkyExposure()
    : openGround(flatGround())
{
}

void SkyExposure::visit(ShaderVisitor& visitor)
{
    visitor("skyRoofHeights", roofHeights);
    visitor("skyRoofSampler", roofSampler);
    visitor("skyMapOrigin", mapOrigin);
    visitor("skyMapExtent", mapExtent);
    visitor("skyShare", share);
    visitor("skyEye", eye);
    visitor("skyEastwards", eastwards);
    visitor("skyUpwards", upwards);
    visitor("skySouthwards", southwards);
    visitor("skyAloft", aloft);
    bouncedLight.visit(visitor);
}

void SkyExposure::set(const ShownBakedLight& bakedLight,
                      const EACPModels::SceneCamera& camera,
                      const Light& light)
{
    const auto isLoaded = bakedLight.light != nullptr;
    const auto& map = isLoaded ? bakedLight.light->roofHeights : openGround;
    const auto extent = map.grid.extent();

    roofHeights = map.texture;
    roofSampler = map.sampler;
    mapOrigin = {map.grid.origin.x, map.grid.origin.z};
    mapExtent = {extent.x, extent.z};
    share = isLoaded ? bakedLight.share : 0.f;
    bouncedLight.set(isLoaded ? bakedLight.light->bouncedLight : openGround);

    eye = camera.eye;
    eastwards = transformDirection(camera.view, Vec3 {1.f, 0.f, 0.f});
    upwards = transformDirection(camera.view, Vec3 {0.f, 1.f, 0.f});
    southwards = transformDirection(camera.view, Vec3 {0.f, 0.f, 1.f});
    aloft = light.aloft;
}

Float3 SkyExposure::toWorldAxes(const Float3& inView) const
{
    return float3(
        dot(inView, eastwards), dot(inView, upwards), dot(inView, southwards));
}

WorldSurface SkyExposure::inWorld(const Float3& position, const Float3& normal) const
{
    return {eye + toWorldAxes(position), toWorldAxes(normal)};
}

SkyExposure::Outlook SkyExposure::outlookTo(const Vec2& side,
                                            const WorldSurface& surface) const
{
    constexpr auto towardsSun = Vec2 {-0.395f, 0.84f};
    constexpr auto metresOffSurface = 1.27f;
    constexpr auto metresAboveSurface = 1.35f;

    auto centre =
        surface.position.xz() + metresOffSurface * surface.normal.xz() - mapOrigin;
    auto height = surface.position.y() + metresAboveSurface;

    auto slopeToRoofs = [&](float metres, float mipLevel)
    {
        auto place =
            float2(centre.x() + side.x * metres, centre.y() + side.y * metres)
            / mapExtent;
        auto root = sampleLevel(roofHeights, roofSampler, place, mipLevel).x();

        return (World::BakedMap::greatestHeight * root * root - height) / metres;
    };

    auto closeSlope = slopeToRoofs(6.f, 0.18f);
    auto slope = max(closeSlope, slopeToRoofs(15.f, 0.73f));
    slope = max(slope, slopeToRoofs(31.f, 1.29f));
    slope = max(slope, slopeToRoofs(59.f, 1.99f));
    slope = max(slope, slopeToRoofs(107.f, 2.61f));
    slope = max(slope, 0.f);

    auto facing = surface.normal.x() * side.x + surface.normal.z() * side.y
                  + 0.7f * surface.normal.y();
    auto weight = 0.08f + max(facing, 0.f);
    auto squared = slope * slope;
    auto sine = slope / sqrt(1.f + squared);
    auto wall = sine * (1.27f - 0.27f * sine);
    auto sideToSun = side.x * towardsSun.x + side.y * towardsSun.y;

    return {.weight = weight,
            .hiddenSky = weight * squared / (1.f + squared),
            .hiddenSkyline = weight * wall,
            .openingToSun = weight * (1.f - wall) * sideToSun,
            .closeWalls = between(0.12f, 1.1f, closeSlope)};
}

Enclosure SkyExposure::enclosureOf(const WorldSurface& surface) const
{
    auto sum = outlookTo(sideAt(0), surface);

    for (auto side = 1; side < numSides; ++side)
        sum = sum + outlookTo(sideAt(side), surface);

    auto weight = max(sum.weight, 0.1f);

    return {.hiddenSky = sum.hiddenSky / weight,
            .hiddenSkyline = sum.hiddenSkyline / weight,
            .openingToSun = sum.openingToSun / weight,
            .indoors = between(5.9f, 7.99f, sum.closeWalls)};
}

Float3 SkyExposure::amongWalls(const Float3& radiance,
                               const Enclosure& enclosure,
                               const SeenLight& seen) const
{
    constexpr auto skylightOnGround = Vec3 {0.119f, 0.141f, 0.163f};
    constexpr auto skylightOnWalls = Vec3 {0.06f, 0.07f, 0.086f};
    constexpr auto pavementGlow = Vec3 {0.06f, 0.01f, -0.05f};
    constexpr auto blockedSkylight = Vec3 {0.95f, 1.f, 1.08f};
    constexpr auto coolScatter = Vec3 {0.965f, 0.985f, 1.04f};
    constexpr auto warmScatter = Vec3 {1.14f, 1.f, 0.897f};

    auto luminance = luminanceOf(seen.radiance);
    auto nearby =
        streetShare(seen.depth) * outside(36.f, 118.f, seen.depth) * (1.f - aloft);
    auto weight = nearby * between(0.008f, 0.066f, nearby) * seen.flatness
                  * (1.f - 0.73f * enclosure.indoors);

    auto sideways = 1.f - abs(seen.normalHeight);
    auto hidden = mix(enclosure.hiddenSky, enclosure.hiddenSkyline, sideways);
    auto open = 1.f - hidden;
    auto sunlitOpposite = clamp(0.5f + 0.75f * enclosure.openingToSun, 0.f, 1.f);

    auto blocked = hidden * (0.197f + 0.294f * sideways)
                   * outside(0.16f, 0.82f, luminance)
                   * (0.4f + 0.6f * between(0.007f, 0.061f, luminance));
    auto change = scaled(skylightOnGround, open * max(seen.normalHeight, 0.f))
                  + scaled(skylightOnWalls, open * sideways)
                  + scaled(pavementGlow, max(-seen.normalHeight, 0.f))
                  - scaled(blockedSkylight, blocked);

    auto hue = clamp(seen.radiance / max(luminance, 0.011f), 0.027f, 2.36f);
    auto scatter = weight * between(0.002f, 0.042f, luminance)
                   * outside(0.22f, 0.65f, luminance)
                   * (0.026f + 0.012f * sunlitOpposite) * hidden
                   * (0.47f + 0.32f * sideways);

    return radiance * (1.f + weight * change)
           + scatter * blended(coolScatter, warmScatter, sunlitOpposite)
                 * mix(1.f, hue, 0.82f);
}

Float3 SkyExposure::lightWithin(const Enclosure& enclosure,
                                const SeenLight& seen,
                                const Float3& bounced) const
{
    auto radiance =
        underHiddenSky(enclosure, seen) + reflectedOnwards(bounced, enclosure, seen);

    return amongWalls(radiance, enclosure, seen);
}

Float3 SkyExposure::exposed(EACPModels::Blocks::ComposedProgram& program,
                            const Float3& radiance,
                            const Float3& position,
                            const SurfaceFacing& facing) const
{
    auto result = program.var(radiance);
    auto depth = -position.z();

    program.ifThen(share > 0.f && depth <= farthestDepth,
                   [&]
                   {
                       auto surface = inWorld(position, facing.normal);
                       auto lit = lightWithin(enclosureOf(surface),
                                              {.radiance = radiance,
                                               .depth = depth,
                                               .normalHeight = surface.normal.y(),
                                               .flatness = facing.flatness},
                                              bouncedLight.arrivingAt(
                                                  surface.position, surface.normal));
                       result = mix(radiance, lit, share);
                   });

    return result.get();
}
} // namespace blendiny::Render
