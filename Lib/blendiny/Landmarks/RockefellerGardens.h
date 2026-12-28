#pragma once

#include "Landmark.h"

// The sunken plaza of Rockefeller Center, raised to street level, in the axes of the
// street grid: +x is Fifth Avenue and +z is downtown. Heights are above the paving.
namespace blendiny::Landmarks::RockefellerGardens
{
// The plan, heights and colours are from districts/rockefeller.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
inline constexpr auto pale = Shapes::SrgbColour {0xda, 0xd0, 0xbf};
inline constexpr auto granite = Shapes::SrgbColour {0x51, 0x4f, 0x49};
inline constexpr auto bronze = Shapes::SrgbColour {0x69, 0x52, 0x39};
inline constexpr auto brass = Shapes::SrgbColour {0xc7, 0x9b, 0x52};

inline constexpr auto rinkMiddle = World::PointXZ {31.52f, -6.03f};

// Where solids that stand on the ground start.
inline constexpr auto belowThePaving = -0.1f;

// The gilded Titan with his mountain, ring and basin, before a wall of red granite.
// He faces +z, and stands on the axis.
eacp::Vector<Solid> prometheus();

// The part of prometheus() that is gold and has limbs, a head and scarves.
void addPrometheusFigure(eacp::Vector<Solid>& solids);

// The poles around the rink and along both streets.
void addFlags(Landmark& landmark);
} // namespace blendiny::Landmarks::RockefellerGardens
