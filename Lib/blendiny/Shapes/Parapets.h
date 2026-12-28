#pragma once

#include "RoofFrame.h"

namespace blendiny::Shapes
{
struct ParapetSize
{
    static constexpr auto shortestEdge = 1.56f;

    // Metres in from the wall.
    static constexpr auto outerFace = 0.065f;
    static constexpr auto innerFace = 0.227f;
};

// One straight piece of parapet, in world metres.
struct Parapet
{
    // Along the edge of the roof, with the wall below on the left.
    World::PointXZ outerFrom;
    World::PointXZ outerTo;
    World::PointXZ innerFrom;
    World::PointXZ innerTo;

    // Whether another parapet hides that end.
    bool isFromJoined = false;
    bool isToJoined = false;
};

// Metres above the roof, by wall type.
float parapetHeightOf(int wallType);

// Along the outline and the courtyards of one roof, except where it lies within
// one of `taller`.
eacp::Vector<Parapet> parapetsOf(const Prism& roof,
                                 const eacp::Vector<const Prism*>& taller);
} // namespace blendiny::Shapes
