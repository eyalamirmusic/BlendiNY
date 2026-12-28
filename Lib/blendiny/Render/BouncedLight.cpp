#include "BouncedLight.h"

#include "LensCurves.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
// Keeps the filter from mixing one slice with the next. As shares of all slices
// together.
constexpr auto firstColumnShare = 0.001f;
constexpr auto lastColumnShare = 0.332f;
constexpr auto firstRowShare = 0.001f;
constexpr auto lastRowShare = 0.999f;

Float insideLowestSlice(const Float2& place)
{
    auto isInside = place.x() >= firstColumnShare && place.x() <= lastColumnShare
                    && place.y() >= firstRowShare && place.y() <= lastRowShare;

    return select(isInside, 1.f, 0.f);
}

// How much of the light comes from walls that the sun tints warm.
Float warmthOf(const Float4& slice)
{
    return slice.w() / max(slice.x(), 0.012f);
}
} // namespace

void BouncedLight::visit(ShaderVisitor& visitor)
{
    visitor("bounceMap", map);
    visitor("bounceSampler", mapSampler);
    visitor("bounceOrigin", mapOrigin);
    visitor("bounceExtent", mapExtent);
    visitor("bounceScale", scale);
}

void BouncedLight::set(const BakedMapTexture& mapToUse)
{
    const auto extent = mapToUse.grid.extent();

    map = mapToUse.texture;
    mapSampler = mapToUse.sampler;
    mapOrigin = {mapToUse.grid.origin.x, mapToUse.grid.origin.z};
    mapExtent = {extent.x, extent.z};
    scale = mapToUse.grid.scale;
}

Float3 BouncedLight::arrivingAt(const Float3& position, const Float3& normal) const
{
    constexpr auto metresOffWall = 2.85f;
    constexpr auto metresPerGroundUnit = 100.f;
    constexpr auto paleWalls = Vec3 {1.12f, 0.968f, 0.82f};
    constexpr auto warmWalls = Vec3 {1.58f, 0.83f, 0.47f};

    auto place =
        (position.xz() + metresOffWall * normal.xz() - mapOrigin) / mapExtent;

    auto sliceAt = [&](float columnShare)
    {
        return sampleLevel(
            map, mapSampler, float2(place.x() + columnShare, place.y()), 0.f);
    };

    auto low = sliceAt(0.f);
    auto middle = sliceAt(1.f / 3.f);
    auto high = sliceAt(2.f / 3.f);

    auto height = position.y() - metresPerGroundUnit * middle.w();
    auto aboveShops = between(3.1f, 18.f, height);
    auto aboveStreet = between(18.f, 51.f, height);

    auto light =
        mix(mix(low.xyz(), middle.xyz(), aboveShops), high.xyz(), aboveStreet);
    auto warmth = clamp(mix(warmthOf(low), warmthOf(high), aboveStreet), 0.f, 1.f);

    auto fromAround = light.x() * (0.72f + 0.23f * normal.y());
    auto fromAhead = (2.f * light.y() - light.x()) * normal.x()
                     + (2.f * light.z() - light.x()) * normal.z();
    auto received = max(fromAround + 0.68f * fromAhead, 0.f) * scale
                    * outside(51.f, 118.f, height) * between(-2.6f, 0.15f, height)
                    * insideLowestSlice(place);

    return blended(paleWalls, warmWalls, warmth) * received;
}
} // namespace blendiny::Render
