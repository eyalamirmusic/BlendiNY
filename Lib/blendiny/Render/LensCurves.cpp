#include "LensCurves.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

Float3 scaled(const Vec3& colour, const Float& amount)
{
    return float3(amount * colour.x, amount * colour.y, amount * colour.z);
}

Float3 blended(const Vec3& from, const Vec3& to, const Float& amount)
{
    return float3(mix(from.x, to.x, amount),
                  mix(from.y, to.y, amount),
                  mix(from.z, to.z, amount));
}

Float between(float start, float end, const Float& value)
{
    return smoothstep(start, end, value);
}

Float outside(float start, float end, const Float& value)
{
    return 1.f - smoothstep(start, end, value);
}

Float streetShare(const Float& depth)
{
    return between(0.95f, 2.7f, depth) * outside(170.f, 380.f, depth);
}
} // namespace blendiny::Render
