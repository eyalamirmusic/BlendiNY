#include "FacadeFilter.h"

#include <algorithm>

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
Float outgrows(const Float& pixel, const Float& cell)
{
    constexpr auto starts = 0.2f;
    constexpr auto isDone = 0.7f;

    return smoothstep(starts, isDone, pixel / cell);
}
} // namespace

Float openLengthBefore(const Float& distance,
                       const Float& pitch,
                       const Float& start,
                       const Float& size)
{
    auto repeats = floor(distance / pitch);
    auto intoRepeat = distance - repeats * pitch;

    return repeats * size + clamp(intoRepeat - start, 0.f, size);
}

FilterSpan::FilterSpan(const Float& centre,
                       const Float& pixel,
                       const Float& pitch,
                       const Float& wallLength)
{
    constexpr auto startsWidening = 0.42f;
    constexpr auto isWhole = 1.25f;

    auto repeatsInPixel = pixel / pitch;
    auto wholeRepeats = max(round(repeatsInPixel), 1.f) * pitch;
    auto widened = mix(
        pixel, wholeRepeats, smoothstep(startsWidening, isWhole, repeatsInPixel));

    length = min(widened, wallLength);
    from = clamp(centre - length * 0.5f, 0.f, wallLength - length);
}

FilterSpan spanAcross(const FacadeLayout& layout, const FacadePlace& place)
{
    return {place.along, place.pixelWidth, layout.bayWidth, layout.width};
}

FilterSpan spanUpwards(const FacadeLayout& layout, const FacadePlace& place)
{
    return {place.up, place.pixelHeight, place.storeyHeight, layout.rise};
}

Float DrawnStoreys::fromFoot(const Float& up) const
{
    return clamp(up, lowest, highest) - foot;
}

DrawnStoreys drawnStoreys(const FacadeLayout& layout, const FacadePlace& place)
{
    // A pixel that touches the ground storey or the one above it from the other
    // sees the wall between their windows. Only one that outgrows its storey sees
    // more windows there.
    auto isFar = outgrowsStorey(place);

    return {select(place.isGroundStorey, 0.f, layout.groundStorey * (1.f - isFar)),
            select(place.isGroundStorey,
                   mix(layout.groundStorey, layout.storeysTop, isFar),
                   layout.storeysTop),
            place.up - place.upStorey};
}

Float outgrowsBay(const FacadeLayout& layout, const FacadePlace& place)
{
    return outgrows(place.pixelWidth, layout.bayWidth);
}

Float outgrowsStorey(const FacadePlace& place)
{
    return outgrows(place.pixelHeight, place.storeyHeight);
}

Float valueOfType(const UInt& type, const std::array<float, 10>& values)
{
    auto numEqualTo = [&](float value) { return std::ranges::count(values, value); };
    auto commonest = *std::ranges::max_element(values, {}, numEqualTo);
    auto value = select(type == 0u, values[0], commonest);

    for (auto index = std::size_t {1}; index < values.size(); ++index)
        if (values[index] != commonest)
            value = select(type == (unsigned) index, values[index], value);

    return value;
}

Float3 selectColour(const Bool& condition,
                    const eacp::Maths::Vec3& whenTrue,
                    const eacp::Maths::Vec3& whenFalse)
{
    return float3(select(condition, whenTrue.x, whenFalse.x),
                  select(condition, whenTrue.y, whenFalse.y),
                  select(condition, whenTrue.z, whenFalse.z));
}
} // namespace blendiny::Render
