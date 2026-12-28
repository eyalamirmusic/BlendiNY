#include "Rod.h"

#include <cmath>

namespace blendiny::Render
{
namespace
{
Vec3 acrossRod(const Vec3& along, const Vec3& wanted)
{
    constexpr auto shortest = 1e-3f;
    const auto across = wanted - along * dot(wanted, along);

    if (length(across) > shortest)
        return normalize(across);

    const auto isSteep = std::abs(along.y) > 0.5f;
    const auto other = isSteep ? Vec3 {1.f, 0.f, 0.f} : Vec3 {0.f, 1.f, 0.f};
    return normalize(other - along * dot(other, along));
}
} // namespace

RodInstance RodInstance::from(const Rod& rod)
{
    const auto along = normalize(rod.to - rod.from);
    const auto isSquare = rod.shape == RodShape::Square;
    const auto& colour = rod.colour;

    return {.start = rod.from,
            .end = rod.to,
            .colourAndShape = eacp::GPU::UNorm8x4::fromFloats(
                colour.r, colour.g, colour.b, isSquare ? 1.f : 0.f),
            .thicknesses = eacp::GPU::Float16x2::from(
                rod.thickness, rod.farThickness.value_or(rod.thickness)),
            .facing = packedNormal(acrossRod(along, rod.facing))};
}
} // namespace blendiny::Render
