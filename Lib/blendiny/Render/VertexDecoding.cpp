#include "VertexDecoding.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
Float linearChannelFromSrgb(const Float& encoded)
{
    return select(encoded <= 0.04045f,
                  encoded * (1.f / 12.92f),
                  pow((encoded + 0.055f) * (1.f / 1.055f), 2.4f));
}
} // namespace

Float3 linearFromSrgb(const Float3& encoded)
{
    return float3(linearChannelFromSrgb(encoded.x()),
                  linearChannelFromSrgb(encoded.y()),
                  linearChannelFromSrgb(encoded.z()));
}

Float3 normalFromOctahedral(const Float2& packed)
{
    auto z = 1.f - abs(packed.x()) - abs(packed.y());
    auto fold = max(0.f - z, 0.f);
    auto unfold = [&](const Float& value)
    { return value + select(value >= 0.f, 0.f - fold, fold); };

    return normalize(float3(unfold(packed.x()), unfold(packed.y()), z));
}
} // namespace blendiny::Render
