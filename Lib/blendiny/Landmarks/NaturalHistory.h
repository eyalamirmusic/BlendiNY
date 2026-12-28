#pragma once

#include "RoofsAndPanels.h"

// The American Museum of Natural History, in its own axes: +x is uptown and +z is
// Central Park West, so 77th Street is at -x. Heights are above the terrain at the
// centre; the streets around are up to 5 m higher.
namespace blendiny::Landmarks::NaturalHistory
{
// The plan, heights and colours are from districts/amnh.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
inline constexpr auto sandstone = Shapes::SrgbColour {0xb6, 0x88, 0x76};
inline constexpr auto granite = Shapes::SrgbColour {0xd2, 0xc7, 0xb3};
inline constexpr auto stone = Shapes::SrgbColour {0xbf, 0xb4, 0xa2};
inline constexpr auto paleStone = Shapes::SrgbColour {0xe4, 0xdb, 0xcc};
inline constexpr auto shadedStone = Shapes::SrgbColour {0xa3, 0x96, 0x88};
inline constexpr auto redStone = Shapes::SrgbColour {0x96, 0x65, 0x54};
inline constexpr auto redTiles = Shapes::SrgbColour {0x79, 0x3a, 0x2c};
inline constexpr auto bronze = Shapes::SrgbColour {0x3c, 0x39, 0x30};
inline constexpr auto glass = Shapes::SrgbColour {0x34, 0x40, 0x47};

// Where solids that stand on the ground start.
inline constexpr auto belowTheGround = -2.4f;

// The middle of the front on 77th Street.
inline constexpr auto southAxis = -0.71f;

// The middle of the Roosevelt Memorial, and the floor under its arch.
inline constexpr auto memorialAxis = 20.1f;
inline constexpr auto memorialFloor = 8.55f;

// Seen from above, in the museum's axes.
struct Plan
{
    World::PointXZ middle {};
    float width = 0.f;
    float depth = 0.f;
};

// Blank walls on the ground, which stop a walker too.
void addWalls(Landmark& landmark,
              const Plan& plan,
              float top,
              Shapes::SrgbColour colour);

// Four slopes up to a level top, `topShare` as wide and as deep as the foot.
struct Roof
{
    Plan plan {};
    float foot = 0.f;
    float rise = 0.f;
    float topShare = 0.f;
    Shapes::SrgbColour colour {};
};

void addRoof(Landmark& landmark, const Roof& roof);

void addBox(eacp::Vector<Solid>& solids,
            const eacp::Maths::Vec3& middle,
            const eacp::Maths::Vec3& size,
            Shapes::SrgbColour colour);

// Glass with a transom, a sill and a frame, on a wall that faces away from the
// solids' axis. Its middle is on that wall, as a beam's end is.
struct Window
{
    eacp::Maths::Vec3 middle {};
    float width = 0.f;
    float height = 0.f;

    // Raises the frame to a half circle over the glass.
    bool hasArch = false;

    Shapes::SrgbColour frame = sandstone;
};

void addWindow(eacp::Vector<Solid>& solids, const Window& window);

// As a window, with fewer parts.
void addPlainWindow(eacp::Vector<Solid>& solids,
                    const eacp::Maths::Vec3& middle,
                    float width,
                    float height,
                    Shapes::SrgbColour frame = stone,
                    Shapes::SrgbColour sill = granite);

// Each adds its solids and street walls.
void addSouthFront(Landmark& landmark);
void addSouthPorch(Landmark& landmark);

// The middle of the front on Central Park West, with its columns and arch.
void addRooseveltMemorial(Landmark& landmark);

// The memorial's stairs and terraces, up from the sidewalk.
void addForecourt(Landmark& landmark);

// Both sides of the memorial.
void addParkWings(Landmark& landmark);

// The Rose Center on 81st Street: a glass cube around the Hayden Sphere.
void addRoseCenter(Landmark& landmark);

// The Gilder Center on Columbus Avenue.
void addGilderCenter(Landmark& landmark);
} // namespace blendiny::Landmarks::NaturalHistory
