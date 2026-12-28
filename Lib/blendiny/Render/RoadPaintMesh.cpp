#include "RoadPaintMesh.h"

#include <eacp/GPU/Codegen/PackedScalars.h>

#include <cmath>
#include <cstdint>
#include <limits>

namespace blendiny::Render
{
namespace
{
constexpr auto fullByte = 255.f;

float linearFromSrgbByte(std::uint8_t encoded)
{
    auto channel = (float) encoded / fullByte;
    return channel <= 0.04045f ? channel / 12.92f
                               : std::pow((channel + 0.055f) / 1.055f, 2.4f);
}

float srgbFromLinearLight(float linear)
{
    return linear <= 0.0031308f ? linear * 12.92f
                                : 1.055f * std::pow(linear, 1.f / 2.4f) - 0.055f;
}

eacp::GPU::UNorm8x4 packedColourAndSymbol(const RoadPaintStroke& stroke)
{
    auto& [red, green, blue, alpha] = stroke.colour.values;
    auto tone = (float) alpha / fullByte;

    auto toned = [&](std::uint8_t channel)
    { return srgbFromLinearLight(linearFromSrgbByte(channel) * tone); };

    return eacp::GPU::UNorm8x4::fromFloats(
        toned(red), toned(green), toned(blue), (float) stroke.symbol / fullByte);
}
} // namespace

RoadPaintSymbol RoadPaintPiece::symbol() const
{
    return (RoadPaintSymbol) colourAndSymbol.values[3];
}

Vec3 RoadPaintPiece::cornerAt(int corner) const
{
    constexpr auto largestShort = (float) std::numeric_limits<std::int16_t>::max();
    constexpr auto largestByte = (float) std::numeric_limits<std::uint8_t>::max();

    auto width = eacp::GPU::halfToFloat(strokeSize.values[1]);
    auto directionX = (float) direction.values[0] / largestShort;
    auto directionZ = (float) direction.values[1] / largestShort;

    auto metresAlong = (float) along.values[corner] / largestShort * roadPaintReach;
    auto metresAcross = ((float) across.values[corner] / largestByte - 0.5f) * width;
    auto metresUp = (float) rise.values[corner] / largestShort * roadPaintRise;

    return strokeCentre
           + Vec3 {directionX * metresAlong + directionZ * metresAcross,
                   metresUp,
                   directionZ * metresAlong - directionX * metresAcross};
}

void RoadPaintMesh::add(const RoadPaintStroke& stroke,
                        const Vec3& normal,
                        const std::array<RoadPaintCorner, 4>& corners)
{
    using namespace eacp::GPU;

    auto& [a, b, c, d] = corners;

    auto along = [](const RoadPaintCorner& corner)
    { return corner.along / roadPaintReach; };

    auto across = [&](const RoadPaintCorner& corner)
    { return corner.across / stroke.width + 0.5f; };

    auto rise = [&](const RoadPaintCorner& corner)
    { return (corner.height - stroke.centre.y) / roadPaintRise; };

    pieces.add(
        {.strokeCentre = stroke.centre,
         .direction = SNorm16x2::from(stroke.direction.x, stroke.direction.y),
         .strokeSize = Float16x2::from(stroke.length, stroke.width),
         .colourAndSymbol = packedColourAndSymbol(stroke),
         .normal = packedNormal(normal),
         .along = SNorm16x4::from(along(a), along(b), along(c), along(d)),
         .across = UNorm8x4::fromFloats(across(a), across(b), across(c), across(d)),
         .rise = SNorm16x4::from(rise(a), rise(b), rise(c), rise(d))});

    for (auto corner = 0; corner < (int) corners.size(); ++corner)
        bounds.include(pieces.back().cornerAt(corner));
}
} // namespace blendiny::Render
