#pragma once

#include <blendiny/World/Terrain.h>
#include <blendiny/World/Tile.h>

#include <cstdint>
#include <optional>

namespace blendiny::Shapes
{
// Whether a ring's points run in the survey's order or backwards.
enum class Winding : std::uint8_t
{
    surveyed,
    reversed
};

// An upright solid with a flat roof. Heights are in metres above sea level.
struct Prism
{
    float bottom = 0.f;
    float top = 0.f;

    // False for a part that starts above the ground. The walls of one that
    // stands on it must reach below `bottom` wherever the ground is lower.
    bool standsOnGround = false;

    // The outline and the holes are wound so that (-dz, dx) along every edge
    // points out of the solid.
    World::Ring outline;
    eacp::Vector<World::Ring> holes;

    Winding outlineWinding = Winding::surveyed;

    // One per hole.
    eacp::Vector<Winding> holeWindings;

    // Into World::Building::roofSurvey. None for the main prism, whose rings are
    // the building's own, and for an inferred setback.
    std::optional<int> surveySection;

    // Invented for a tall building without a roof survey: the building's outline
    // shrunk towards the centre of its bounds.
    bool isInferredSetback = false;

    // The outline at `top` where it is not the one at the bottom: as many points,
    // wound the same way. Triangles join the two, all flat, in pairs: triangle 2n
    // stands on edge n and ends in top point n, and 2n + 1 hangs from the top's
    // edge n down to point n + 1. Only for a solid above the ground, without holes.
    World::Ring topOutline;
};

// Metres from a building's base up to its underside: 0 except for the four that
// span the High Line.
float groundClearanceOf(int bin);

// The main prism comes first, followed by the higher parts of the roof survey or
// the inferred setbacks from the lowest up. Leaves out anything lower than 10 cm or below the building's clearance.
eacp::Vector<Prism> prismsOf(const World::Building& building,
                             const World::Terrain& terrain);
} // namespace blendiny::Shapes
