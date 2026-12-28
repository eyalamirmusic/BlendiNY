#include "Mesh.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace blendiny::Render
{
std::uint32_t
    Mesh::addVertex(const Vec3& position, const Vec3& normal, const Color& srgb)
{
    const auto index = (std::uint32_t) vertices.size();

    vertices.add({position,
                  packedNormal(normal),
                  eacp::GPU::UNorm8x4::fromFloats(srgb.r, srgb.g, srgb.b, srgb.a)});
    bounds.include(position);

    return index;
}

void Mesh::addTriangle(std::uint32_t a, std::uint32_t b, std::uint32_t c)
{
    indices.add({a, b, c});
}

eacp::GPU::SNorm16x2 packedNormal(const Vec3& unitNormal)
{
    const auto scale =
        1.f
        / (std::abs(unitNormal.x) + std::abs(unitNormal.y) + std::abs(unitNormal.z));
    const auto x = unitNormal.x * scale;
    const auto y = unitNormal.y * scale;

    if (unitNormal.z >= 0.f)
        return eacp::GPU::SNorm16x2::from(x, y);

    return eacp::GPU::SNorm16x2::from(std::copysign(1.f - std::abs(y), x),
                                      std::copysign(1.f - std::abs(x), y));
}

Vec3 unpackedNormal(const eacp::GPU::SNorm16x2& packed)
{
    constexpr auto largest = (float) std::numeric_limits<std::int16_t>::max();
    const auto x = (float) packed.values[0] / largest;
    const auto y = (float) packed.values[1] / largest;
    const auto z = 1.f - std::abs(x) - std::abs(y);
    const auto fold = std::max(-z, 0.f);

    return normalize(
        Vec3 {x - std::copysign(fold, x), y - std::copysign(fold, y), z});
}
} // namespace blendiny::Render
