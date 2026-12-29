// Ported from city/walls.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
#include "WallMaterial.h"

#include "WallField.h"
#include "WallShader.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
Float2 inWallField(const FacadePlace& place, const WallFieldRepeat& repeat)
{
    return float2(place.along / repeat.along, place.up / repeat.up);
}

// The share of a pixel on lines that repeat, which turns into their mean as the
// pixel outgrows the pitch. All lengths are in pitches.
template <typename Width>
Float stoneJointCoverage(const Float& distance,
                         const Width& halfWidth,
                         const Float& pixel)
{
    auto toLine = abs(fract(distance + 0.5f) - 0.5f);
    auto widest = min(2.f * halfWidth / pixel, 1.f);
    auto nearest = clamp((halfWidth - toLine) / pixel + 0.5f, 0.f, widest);

    return mix(nearest, 2.f * halfWidth, smoothstep(0.42f, 1.25f, pixel));
}

Float3 brickwork(const Float3& clean, const WallWeathering& weathering)
{
    constexpr auto pointing = Vec3 {0.149f, 0.127f, 0.103f};
    constexpr auto wallShare = 0.19f;
    constexpr auto pointingShare = 1.f - wallShare;

    auto bricks =
        clean * weathering.variation * (1.f + 0.58f * (weathering.brickTone - 0.5f));
    auto joints = float3(clean.x() * wallShare + pointing.x * pointingShare,
                         clean.y() * wallShare + pointing.y * pointingShare,
                         clean.z() * wallShare + pointing.z * pointingShare)
                  * (1.f + 0.18f * (weathering.pointingTone - 0.5f));

    return mix(bricks, joints, 0.86f * weathering.mortar);
}

Float3 coursedStone(const Float3& clean,
                    const FacadePlace& place,
                    const WallWeathering& weathering)
{
    constexpr auto coursesPerMetre = 2.3f;
    constexpr auto blockWidth = 1.08f;
    constexpr auto bedHalfWidth = 0.009f;
    constexpr auto uprightHalfWidth = 0.007f;
    constexpr auto startsFading = 0.068f;
    constexpr auto isGone = 0.34f;

    auto courses = max(floor(place.storeyHeight * coursesPerMetre + 0.5f), 1.f);
    auto courseHeight = place.storeyHeight / courses;
    auto upCourses = place.upStorey / courseHeight;
    auto stagger = fract(floor(upCourses) * 0.5f);

    auto beds = stoneJointCoverage(
        upCourses, bedHalfWidth / courseHeight, place.pixelHeight / courseHeight);
    auto uprights = stoneJointCoverage(place.along / blockWidth + stagger,
                                       uprightHalfWidth / blockWidth,
                                       place.pixelWidth / blockWidth);

    auto pixel = max(place.pixelWidth, place.pixelHeight);
    auto isNear = 1.f - smoothstep(startsFading, isGone, pixel);

    return clean * weathering.variation
           * (1.f - 0.28f * max(beds, uprights) * isNear);
}
} // namespace

void WallMaterial::load()
{
    field.emplace(makeWallField());
    wallField = *field;
    wallFieldSampler = makeWallFieldSampler();
    scans.load();
}

void WallMaterial::visit(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, wallField, wallFieldSampler);
    scans.visit(visitor);
}

WallWeathering WallMaterial::weatheringAt(const BuildingFields& building,
                                          const FacadePlace& place) const
{
    auto seed = toFloat(building.seed);
    auto patinaStart = float2(fract(seed * 0.019f), fract(seed * 0.021f));

    auto masonry =
        sample(wallField, wallFieldSampler, inWallField(place, wallFieldMasonry));
    auto patina = sample(wallField,
                         wallFieldSampler,
                         inWallField(place, wallFieldPatina) + patinaStart);
    auto streak =
        sample(wallField, wallFieldSampler, inWallField(place, wallFieldStreak)).w();

    auto salt = smoothstep(0.41f, 0.89f, 0.73f * patina.z() + 0.37f * streak);
    auto variation = 1.f + 0.17f * (masonry.w() - 0.5f)
                     + 0.13f * (masonry.z() - 0.5f) + 0.2f * (patina.z() - 0.5f)
                     - 0.16f * salt;

    return {variation, masonry.x(), patina.w(), masonry.y()};
}

Bool isBrick(const BuildingFields& building)
{
    auto type = building.type();
    return building.tint() <= 15u && type != midCenturyOffice && type != curtainWall;
}

WallBackings weatheredBackings(const WallBackings& clean,
                               const BuildingFields& building,
                               const FacadePlace& place,
                               const WallWeathering& weathering)
{
    auto& variation = weathering.variation;
    auto stone = select(isRibbon(building),
                        clean.masonry * variation,
                        coursedStone(clean.masonry, place, weathering));

    return {select(isBrick(building), brickwork(clean.masonry, weathering), stone),
            clean.metal * (0.49f + 0.5f * variation),
            clean.panels * variation};
}
} // namespace blendiny::Render
