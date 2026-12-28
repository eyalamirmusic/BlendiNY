#pragma once

#include "Landmark.h"

#include <initializer_list>

// What the buildings of Times Square share.
namespace blendiny::Landmarks::SignBoards
{
inline constexpr auto cabinet = Shapes::SrgbColour {0x17, 0x1a, 0x21};
inline constexpr auto steel = Shapes::SrgbColour {0x41, 0x46, 0x4d};
inline constexpr auto aluminium = Shapes::SrgbColour {0x97, 0x9d, 0xa3};

// The edge of an outline, from left to right as seen from outside.
struct Edge
{
    // At its middle, facing outwards.
    Frame frame() const;

    float length() const;

    World::PointXZ from;
    World::PointXZ to;
};

// A flat one. `depth` is from the picture to the back of its case, which should lie
// inside what carries it.
Solid sign(const Shapes::ScreenPicture& picture,
           const eacp::Maths::Vec3& middle,
           float width,
           float height,
           float depth);

// A flat picture before a wall. In metres: `along` is to the right of the edge's
// middle, and `reach` from the wall to the picture.
struct WallSign
{
    Shapes::ScreenPicture picture;
    float along = 0.f;
    float middle = 0.f;
    float reach = 0.f;
    float width = 0.f;
    float height = 0.f;
};

// Their cases reach into the wall.
SolidGroup signsOn(const Edge& edge, std::initializer_list<WallSign> signs);

// A picture bent round an upright axis. The turns are as a frame's, from left to
// right.
struct DrumSign
{
    Shapes::ScreenPicture picture;
    float fromTurn = 0.f;
    float toTurn = 0.f;
    float middle = 0.f;
    float radius = 0.f;
    float height = 0.f;
};

SolidGroup drumSign(World::PointXZ axis, const DrumSign& sign, float depth);

Solid block(const eacp::Maths::Vec3& middle,
            const eacp::Maths::Vec3& size,
            Shapes::SrgbColour colour);

Solid bar(const eacp::Maths::Vec3& from,
          const eacp::Maths::Vec3& to,
          float thickness,
          Shapes::SrgbColour colour);
} // namespace blendiny::Landmarks::SignBoards
