#pragma once

#include "Metropolitan.h"

// The New York Public Library, in its own axes: +z is the front on Fifth Avenue and
// +x is uptown. Heights are above the sidewalks, which are level.
namespace blendiny::Landmarks::PublicLibrary
{
// The plan, heights and colours are from districts/library.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
inline constexpr auto chalk = Shapes::SrgbColour {0xee, 0xe9, 0xde};
inline constexpr auto white = Shapes::SrgbColour {0xf8, 0xf4, 0xe9};
inline constexpr auto mist = Shapes::SrgbColour {0xdb, 0xd5, 0xc9};
inline constexpr auto buff = Shapes::SrgbColour {0xb5, 0xa8, 0x9a};
inline constexpr auto shadow = Shapes::SrgbColour {0x94, 0x8b, 0x81};
inline constexpr auto glass = Shapes::SrgbColour {0x38, 0x40, 0x47};
inline constexpr auto bronze = Shapes::SrgbColour {0x58, 0x44, 0x31};

// The walls of the four sides.
inline constexpr auto frontWall = 37.9f;
inline constexpr auto flankWall = 58.89f;
inline constexpr auto backWall = -43.344f;

// The main floor, on which the columns stand.
inline constexpr auto mainFloor = 4.61f;

// Where solids that stand on the ground start.
inline constexpr auto belowTheSidewalks = -0.6f;

using Metropolitan::addBlocks;

// Its base stands on the axis, and is turned to +z.
void addColumn(eacp::Vector<Solid>& solids);

// Plain closed walls, behind everything else.
void addBody(Landmark& landmark);

// Each adds its street walls.
void addSides(Landmark& landmark);
void addTerrace(Landmark& landmark);

// Beside the steps from the sidewalk, on their pedestals.
void addLions(Landmark& landmark);

void addPortico(Landmark& landmark);
void addWings(Landmark& landmark);
void addRoof(Landmark& landmark);
} // namespace blendiny::Landmarks::PublicLibrary
