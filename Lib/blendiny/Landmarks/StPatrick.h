#pragma once

#include "RoofsAndPanels.h"

// St. Patrick's Cathedral, in its own axes: +z is the front on Fifth Avenue and +x
// is East 50th Street.
namespace blendiny::Landmarks::StPatrick
{
// The plan, heights and colours are from districts/patrick.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
inline constexpr auto stone = Shapes::SrgbColour {0xd7, 0xd1, 0xc6};
inline constexpr auto trim = Shapes::SrgbColour {0xe6, 0xe2, 0xd9};
inline constexpr auto dove = Shapes::SrgbColour {0xab, 0xa9, 0xa3};
inline constexpr auto slate = Shapes::SrgbColour {0x43, 0x47, 0x51};
inline constexpr auto copper = Shapes::SrgbColour {0x76, 0x97, 0x8a};
inline constexpr auto shade = Shapes::SrgbColour {0x68, 0x6b, 0x68};
inline constexpr auto bronze = Shapes::SrgbColour {0x45, 0x35, 0x2b};
inline constexpr auto glass = Shapes::SrgbColour {0x19, 0x1d, 0x20};

inline constexpr auto halfNave = 8.06f;

inline constexpr auto fifthAvenueWall = 58.6f;

// Hidden just behind the front on Fifth Avenue.
inline constexpr auto naveWestWall = 58.5f;

// From the middle of the front to the middle of either tower.
inline constexpr auto towerAcross = 12.48f;
inline constexpr auto halfTower = 4.9f;

inline constexpr auto naveEaves = 31.75f;

// Of the slate roofs, which are a little wider than their walls.
inline constexpr auto halfRoof = 8.13f;
inline constexpr auto roofRise = 10.14f;

inline constexpr auto apseMiddle = -31.66f;
inline constexpr auto aisleTop = 15.26f;
inline constexpr auto sanctuaryEastWall = -36.26f;

// Metres from a wall at street level to the front of its buttresses, which is where
// a walker stops.
inline constexpr auto buttressDepth = 0.65f;

// Where solids that stand on the ground start, which slopes.
inline constexpr auto belowTheSidewalks = -3.f;

// Each adds its tiers, solids and street walls.
void addBody(Landmark& landmark);
void addEastEnd(Landmark& landmark);
void addTowers(Landmark& landmark);

// The towers included.
void addFront(Landmark& landmark);

// Moves every side of a convex ring out, and winds it as a tier's outline.
World::Ring grown(World::Ring ring, float distance);

// Blank walls. Those that start on the ground stop a walker too.
void addWalls(Landmark& landmark,
              const World::Ring& plan,
              float bottom,
              float top,
              Shapes::SrgbColour roof);

// A level moulding that stands out from the walls over `plan`.
struct Course
{
    float bottom = 0.f;
    float top = 0.f;
    float proud = 0.f;
    Shapes::SrgbColour colour {};
};

void addCourse(eacp::Vector<Solid>& solids,
               const World::Ring& plan,
               const Course& course);

// The plinth of walls that stand on the ground, down to below the lowest sidewalk.
void addPlinth(eacp::Vector<Solid>& solids, const World::Ring& plan);

// As a panel's.
struct ButtressPlace
{
    float across = 0.f;
    float wall = 0.f;
};

// An upright pier of buttressDepth, without its pinnacle.
Solid buttress(const ButtressPlace& place, float width, float top);

// A dark pointed window in a stone frame.
void addWindow(eacp::Vector<Solid>& solids, const Panel& window);

// A free-standing triangle with a light edge. Its panel's head is all of its height.
void addGablet(eacp::Vector<Solid>& solids, const Panel& gablet);

// A square shaft with a pointed top. Its foot is as a beam's end.
void addPinnacle(eacp::Vector<Solid>& solids,
                 const eacp::Maths::Vec3& foot,
                 float width,
                 float height);

// Its arms run across.
void addCross(eacp::Vector<Solid>& solids,
              const eacp::Maths::Vec3& foot,
              float height);
} // namespace blendiny::Landmarks::StPatrick
