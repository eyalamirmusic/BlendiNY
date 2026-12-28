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
inline constexpr auto slate = Shapes::SrgbColour {0x52, 0x65, 0x6d};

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

// A glass gable on a curb. Its ridge runs along z, and its foot is above the curb.
struct Skylight
{
    eacp::Maths::Vec3 foot {};
    float width = 0.f;
    float depth = 0.f;
    float rise = 0.f;

    // Along the glass on each side of the ridge.
    int numPanes = 1;
};

void addSkylight(Landmark& landmark, const Skylight& skylight);

// A square bar that is only drawn close by. `facing` is as in ThinBar.
void addGlazingBar(Landmark& landmark,
                   const eacp::Maths::Vec3& from,
                   const eacp::Maths::Vec3& to,
                   float thickness,
                   const eacp::Maths::Vec3& facing);

// Each adds its solids and street walls.
void addPavilion(Landmark& landmark);
void addWings(Landmark& landmark, float side);
void addPlaza(Landmark& landmark);

// The low galleries towards the park, and the Robert Lehman Wing's pyramid.
void addRear(Landmark& landmark);

// The Temple of Dendur's hall, which leans its glass uptown. The rear's street wall
// goes around it.
void addDendurHall(Landmark& landmark);
} // namespace blendiny::Landmarks::Metropolitan
