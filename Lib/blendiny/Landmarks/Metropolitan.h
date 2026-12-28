#pragma once

#include "RoofsAndPanels.h"

#include <initializer_list>

// The Metropolitan Museum of Art, in its own axes: +z is the front on Fifth Avenue
// and +x is uptown. Heights are above the plaza, which is level.
namespace blendiny::Landmarks::Metropolitan
{
// The plan, heights and colours are from districts/met.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
inline constexpr auto stone = Shapes::SrgbColour {0xc8, 0xbb, 0xa7};
inline constexpr auto pale = Shapes::SrgbColour {0xd4, 0xc9, 0xb6};
inline constexpr auto cream = Shapes::SrgbColour {0xcf, 0xc2, 0xad};
inline constexpr auto trim = Shapes::SrgbColour {0xb8, 0xa9, 0x94};
inline constexpr auto aged = Shapes::SrgbColour {0xa9, 0x9a, 0x87};
inline constexpr auto dark = Shapes::SrgbColour {0x36, 0x36, 0x32};
inline constexpr auto bronze = Shapes::SrgbColour {0x71, 0x55, 0x38};
inline constexpr auto glass = Shapes::SrgbColour {0x2e, 0x41, 0x49};
inline constexpr auto lead = Shapes::SrgbColour {0x96, 0x97, 0x90};

// Where solids that stand on the ground start.
inline constexpr auto belowThePlaza = -0.6f;

// As box() takes them.
struct Block
{
    eacp::Maths::Vec3 middle {};
    eacp::Maths::Vec3 size {};
    Shapes::SrgbColour colour {};
};

// A side of -1 mirrors them to the downtown half.
void addBlocks(eacp::Vector<Solid>& solids,
               std::initializer_list<Block> blocks,
               float side = 1.f);

// Each adds its solids and street walls.
void addPavilion(Landmark& landmark);
void addWings(Landmark& landmark, float side);
void addPlaza(Landmark& landmark);

// Plain closed masses at the heights of the roofs towards the park.
void addRear(Landmark& landmark);
} // namespace blendiny::Landmarks::Metropolitan
