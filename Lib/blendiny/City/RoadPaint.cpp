#include "RoadPaint.h"

#include <array>

namespace blendiny::City
{
namespace
{
constexpr auto cornersPerTriangle = 3;
using PieceCorners = std::array<std::uint32_t, 4>;

Render::RoadPaintSymbol renderedSymbolOf(Shapes::PaintSymbol symbol)
{
    using enum Shapes::PaintSymbol;

    switch (symbol)
    {
        case None:
            return Render::RoadPaintSymbol::None;
        case BikeAndArrow:
            return Render::RoadPaintSymbol::BikeAndArrow;
        case BikeAndChevrons:
            return Render::RoadPaintSymbol::BikeAndChevrons;
        case BusOnly:
            return Render::RoadPaintSymbol::BusOnly;
    }

    return Render::RoadPaintSymbol::None;
}

// Turned where needed so that its length is the longer side, unless it has a
// symbol to turn with it.
class PackedStroke
{
public:
    explicit PackedStroke(const Shapes::PaintStroke& stroke)
        : isTurned(stroke.width > stroke.length
                   && stroke.symbol == Shapes::PaintSymbol::None)
    {
        constexpr auto fullByte = 255.f;
        auto [red, green, blue] =
            stroke.colour.value_or(Shapes::colourOf(stroke.paint));

        packed.centre = {stroke.centreX, stroke.centreY, stroke.centreZ};
        packed.direction = {stroke.directionX, stroke.directionZ};
        packed.length = stroke.length;
        packed.width = stroke.width;
        packed.colour = eacp::GPU::UNorm8x4::fromFloats((float) red / fullByte,
                                                        (float) green / fullByte,
                                                        (float) blue / fullByte,
                                                        stroke.tone);
        packed.symbol = renderedSymbolOf(stroke.symbol);

        if (isTurned)
        {
            packed.direction = {stroke.directionZ, -stroke.directionX};
            packed.length = stroke.width;
            packed.width = stroke.length;
        }
    }

    Render::RoadPaintCorner cornerOf(const Shapes::PaintVertex& vertex) const
    {
        if (isTurned)
            return {vertex.across, -vertex.along, vertex.y};

        return {vertex.along, vertex.across, vertex.y};
    }

    Render::RoadPaintStroke packed;

private:
    bool isTurned = false;
};

// Joins two triangles that fan out from the same vertex.
template <typename Submit>
void forEachPiece(const eacp::Vector<std::uint32_t>& indices, const Submit& submit)
{
    for (auto first = 0; first < indices.size(); first += cornersPerTriangle)
    {
        auto piece = PieceCorners {indices[first],
                                   indices[first + 1],
                                   indices[first + 2],
                                   indices[first + 2]};
        auto next = first + cornersPerTriangle;

        if (next < indices.size() && indices[next] == piece[0]
            && indices[next + 1] == piece[2])
        {
            piece[3] = indices[next + 2];
            first = next;
        }

        submit(piece);
    }
}
} // namespace

Render::RoadPaintMesh roadPaintOf(const Shapes::RoadMarkingMesh& markings)
{
    auto mesh = Render::RoadPaintMesh {};

    auto strokeOf = [&](const PieceCorners& piece) -> const Shapes::PaintStroke&
    { return markings.strokes[(int) markings.vertices[(int) piece[0]].stroke]; };

    auto addPiece = [&](const PieceCorners& piece)
    {
        auto stroke = PackedStroke {strokeOf(piece)};
        auto& vertex = markings.vertices[(int) piece[0]];

        auto cornerAt = [&](std::size_t corner)
        { return stroke.cornerOf(markings.vertices[(int) piece[corner]]); };

        mesh.add(stroke.packed,
                 {vertex.normalX, vertex.normalY, vertex.normalZ},
                 {cornerAt(0), cornerAt(1), cornerAt(2), cornerAt(3)});
    };

    for (auto addsFills: {true, false})
        forEachPiece(markings.indices,
                     [&](const PieceCorners& piece)
                     {
                         if (Shapes::isFill(strokeOf(piece).paint) == addsFills)
                             addPiece(piece);
                     });

    return mesh;
}
} // namespace blendiny::City
