#pragma once

#include "BuildingLook.h"

#include <blendiny/World/Terrain.h>
#include <blendiny/World/Tile.h>

#include <cstdint>
#include <optional>

namespace blendiny::Shapes
{
enum class PaintKind
{
    White,
    Yellow,
    Green,
    Red
};

// What a stroke shows, read by a driver who looks along its direction.
enum class PaintSymbol
{
    // All of its rectangle.
    None,

    BikeAndArrow,
    BikeAndChevrons,
    BusOnly
};

SrgbColour colourOf(PaintKind paint);

// The green and red of cycle and bus lanes, which other paint has to cover.
bool isFill(PaintKind paint);

// Metres above the terrain, of all paint alike. It is close enough to the road
// that whoever draws it has to keep the two apart.
float paintLevel();

struct PaintVertex
{
    // World metres.
    float x = 0.f;
    float y = 0.f;
    float z = 0.f;

    float normalX = 0.f;
    float normalY = 1.f;
    float normalZ = 0.f;

    // Metres from the stroke's centre.
    float along = 0.f;
    float across = 0.f;

    // Into RoadMarkingMesh::strokes.
    std::uint32_t stroke = 0;
};

// One painted rectangle.
struct PaintStroke
{
    PaintKind paint = PaintKind::White;
    PaintSymbol symbol = PaintSymbol::None;

    // World metres.
    float centreX = 0.f;
    float centreY = 0.f;
    float centreZ = 0.f;

    float length = 0.f;
    float width = 0.f;

    // The unit vector along the stroke's length. Across it is (z, -x).
    float directionX = 0.f;
    float directionZ = 1.f;

    // Metres from the marking's centre to the stroke's, along the marking's
    // local x axis.
    float centreAcross = 0.f;

    // Multiplies the colour in linear light, 0.75 to 1.
    float tone = 1.f;

    // From 0, fresh, to 1.
    float age = 0.f;

    // In place of the paint's.
    std::optional<SrgbColour> colour {};
};

// Triangles are counter-clockwise seen from above.
struct RoadMarkingMesh
{
    eacp::Vector<PaintVertex> vertices;
    eacp::Vector<std::uint32_t> indices;
    eacp::Vector<PaintStroke> strokes;
};

// The tile's own markings. Crosswalks and stop lines are fitted to the kerbs around them; near the
// tile's border that needs the ground and markings of the tiles around it.
RoadMarkingMesh
    roadMarkingMeshOf(const World::Tile& tile,
                      const World::Terrain& terrain,
                      const eacp::Vector<const World::Tile*>& neighbours = {});

// One flat colour on any ground, such as a court or one of its lines.
struct PaintedRectangle
{
    World::PointXZ centre;

    // Its length runs along the local z axis: see World/Angles.h.
    float yaw = 0.f;

    // Metres.
    float width = 0.f;
    float length = 0.f;

    SrgbColour colour;

    // Metres above the terrain.
    float level = 0.f;
};

// Draped over the terrain as road markings are.
void addPaintedRectangle(RoadMarkingMesh& mesh,
                         const PaintedRectangle& rectangle,
                         const World::Terrain& terrain);

// A crosswalk on which every bar has room, once fitted to the kerbs.
struct WholeCrosswalk
{
    // Into Tile::roadMarkings.
    int marking = 0;

    // The centres of the outermost bars, in metres from the marking's centre along its
    // local x axis.
    double lowestBar = 0.0;
    double highestBar = 0.0;
};

// Of the tile's own markings, as roadMarkingMeshOf() paints them.
eacp::Vector<WholeCrosswalk>
    wholeCrosswalksOf(const World::Tile& tile,
                      const eacp::Vector<const World::Tile*>& neighbours = {});
} // namespace blendiny::Shapes
