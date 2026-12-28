#pragma once

#include "Landmark.h"

namespace blendiny::Landmarks
{
// The level foot of a roof. Its middle is as a beam's end.
struct RoofBase
{
    eacp::Maths::Vec3 middle = {};
    float width = 0.f;
    float depth = 0.f;
};

enum class Ridge
{
    across,
    outwards
};

// Two slopes that meet in a ridge as long as the base, between upright triangles.
Frustum gable(const RoofBase& base, float rise, Ridge ridge);

// Four equal slopes, up to a ridge along the longer sides. A pyramid over a square.
Frustum hip(const RoofBase& base, float rise);

// Four slopes up to a level top, whose size is across and outwards. A size of 0
// makes a ridge, and two make a pyramid.
Frustum hip(const RoofBase& base, float rise, World::PointXZ topSize);

// The outline of a window on a wall that faces away from the solids' axis.
struct Panel
{
    // Of its middle, to the right of the axis seen from outside.
    float across = 0.f;

    float foot = 0.f;
    float width = 0.f;

    // Up to the top of its head.
    float height = 0.f;

    // Metres from the axis to the wall, and from there to the panel's front. Its
    // back is as deep inside the wall.
    float wall = 0.f;
    float proud = 0.05f;

    // Of the head, at most the height. Without one, a round head is a half circle,
    // and a pointed one has the proportions of an equilateral triangle.
    std::optional<float> rise = {};

    // Edges along the head, an even number.
    int steps = 12;
};

Slab archedPanel(const Panel& panel);

// Its rise is at least half its width.
Slab pointedPanel(const Panel& panel);

// A raised band around a round-headed opening, whose middle is on the solids' axis.
struct ArchMoulding
{
    // Where its two straight sides start, at the springing if it has none.
    float foot = 0.f;
    float springing = 0.f;

    // Of its inner edge.
    float radius = 0.f;
    float width = 0.f;

    // As a panel's.
    float wall = 0.f;
    float proud = 0.f;

    // Edges along the head.
    int steps = 20;
};

Sweep mouldingAround(const ArchMoulding& moulding);
} // namespace blendiny::Landmarks
