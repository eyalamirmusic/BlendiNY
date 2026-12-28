#pragma once

#include "Landmark.h"

#include <initializer_list>

// The Guggenheim Museum, in its own axes: +z is the front on Fifth Avenue and -x is
// 89th Street.
namespace blendiny::Landmarks::Guggenheim
{
// The plan, heights and colours are from districts/guggenheim.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
inline constexpr auto plaster = Shapes::SrgbColour {0xe5, 0xe3, 0xda};
inline constexpr auto cream = Shapes::SrgbColour {0xd2, 0xcb, 0xbc};
inline constexpr auto stone = Shapes::SrgbColour {0xba, 0xaf, 0xa1};
inline constexpr auto shadow = Shapes::SrgbColour {0x88, 0x87, 0x7e};
inline constexpr auto lead = Shapes::SrgbColour {0x85, 0x87, 0x83};
inline constexpr auto metal = Shapes::SrgbColour {0x83, 0x7f, 0x75};
inline constexpr auto glass = Shapes::SrgbColour {0x27, 0x38, 0x3d};
inline constexpr auto darkSteel = Shapes::SrgbColour {0x47, 0x4d, 0x4d};

// So that no gap shows where the ground is lower than at the centre.
inline constexpr auto foundation = -0.6f;

inline constexpr auto rotundaAxis = World::PointXZ {11.44f, 0.57f};

// Just outside the dark windows of the first turn, which would show through it.
inline constexpr auto rotundaGroundRadius = 15.41f;

// A box between two corners.
struct Block
{
    eacp::Maths::Vec3 lowest {};
    eacp::Maths::Vec3 highest {};
    Shapes::SrgbColour colour {};
};

void addBlocks(eacp::Vector<Solid>& solids, std::initializer_list<Block> blocks);

// Around their own axes, without street walls.
SolidGroup rotunda();
SolidGroup smallRotunda();

// Each adds its solids and street walls.
void addTower(Landmark& landmark);
void addLoggia(Landmark& landmark);
} // namespace blendiny::Landmarks::Guggenheim
