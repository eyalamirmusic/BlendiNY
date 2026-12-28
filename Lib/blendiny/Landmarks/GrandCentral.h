#pragma once

#include "RoofsAndPanels.h"

// Grand Central Terminal, in its own axes: +z is the front on 42nd Street and -x is
// Vanderbilt Avenue.
namespace blendiny::Landmarks::GrandCentral
{
// The plan, heights and colours are from districts/central.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
inline constexpr auto stone = Shapes::SrgbColour {0xda, 0xd1, 0xbf};
inline constexpr auto pale = Shapes::SrgbColour {0xee, 0xe2, 0xcc};
inline constexpr auto granite = Shapes::SrgbColour {0xab, 0x9d, 0x90};
inline constexpr auto zinc = Shapes::SrgbColour {0x70, 0x6e, 0x62};
inline constexpr auto iron = Shapes::SrgbColour {0x3c, 0x39, 0x34};
inline constexpr auto glass = Shapes::SrgbColour {0x30, 0x40, 0x4a};

inline constexpr auto copper = Shapes::SrgbColour {0x78, 0x95, 0x88};

// The hall, behind the front block on 42nd Street.
inline constexpr auto hallBack = -43.49f;
inline constexpr auto hallFront = 23.4f;
inline constexpr auto hallTop = 32.09f;

inline constexpr auto halfFrontBlock = 42.985f;
inline constexpr auto frontBlockTop = 33.155f;

// Of the fronts with the arches.
inline constexpr auto southWall = 41.24f;
inline constexpr auto sideWall = 44.69f;

// The terrace along 42nd Street, which carries the raised road.
inline constexpr auto terraceTop = 6.f;
inline constexpr auto terraceFront = 57.27f;

// Where solids that stand on the ground start, which slopes.
inline constexpr auto belowTheSidewalks = -3.f;

// The three fronts with the arches, from their feet to the top of their attics.
void addFronts(Landmark& landmark);

// The shops at street level, and the open hall under the middle of the terrace.
void addStreetLevel(Landmark& landmark);

// The copper roofs of the hall and of the front block.
void addRoof(Landmark& landmark);

// The clock over the middle of the front, with Mercury, Hercules and Minerva.
void addClock(Landmark& landmark);

// The raised road: over the terrace, across 42nd Street and the café, and down to
// Park Avenue. Nothing drives on it.
void addViaduct(Landmark& landmark);

struct Moulding
{
    // Metres outside the arch.
    float width = 0.f;

    // As a slab's.
    float back = 0.f;
    float front = 0.f;

    int steps = 24;
};

Sweep mouldingAround(const Arch& arch, const Moulding& moulding);

// A dark opening with bars, whose middle is on the wall. Its size is across and up.
void addBarredWindow(eacp::Vector<Solid>& solids,
                     Slab::Corner middle,
                     Slab::Corner size,
                     int panesAcross,
                     int panesUp);
} // namespace blendiny::Landmarks::GrandCentral
