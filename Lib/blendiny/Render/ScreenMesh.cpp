#include "ScreenMesh.h"

namespace blendiny::Render
{
namespace
{
eacp::GPU::UNorm8x4 colourAndByte(const Color& srgb, std::uint8_t byte)
{
    auto packed = eacp::GPU::UNorm8x4::fromFloats(srgb.r, srgb.g, srgb.b, 0.f);
    packed.values[3] = byte;
    return packed;
}
} // namespace

void ScreenMesh::addPanel(const ScreenLook& look,
                          const eacp::Maths::Vec2& size,
                          std::span<const Vec3> foot)
{
    if (foot.size() < 2)
        return;

    auto firstVertex = (std::uint32_t) vertices.size();
    auto numPieces = foot.size() - 1;

    for (auto index = std::size_t {0}; index < foot.size(); ++index)
    {
        auto across = size.x * (float) index / (float) numPieces;

        for (auto up: {0.f, size.y})
        {
            auto position = foot[index] + Vec3 {0.f, up, 0.f};
            vertices.add(
                {position,
                 {across, up},
                 size,
                 colourAndByte(look.colours[0], (std::uint8_t) look.pattern),
                 colourAndByte(look.colours[1], look.seed),
                 colourAndByte(look.colours[2], 0)});
            bounds.include(position);
        }
    }

    for (auto piece = std::uint32_t {0}; piece < numPieces; ++piece)
    {
        auto low = firstVertex + piece * 2;
        indices.add({low, low + 2, low + 3});
        indices.add({low, low + 3, low + 1});
    }
}
} // namespace blendiny::Render
