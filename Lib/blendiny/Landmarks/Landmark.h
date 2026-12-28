#pragma once

#include "Loft.h"
#include "ThinBar.h"

#include <blendiny/Shapes/BuildingLook.h>
#include <blendiny/Shapes/ScreenPanel.h>
#include <blendiny/Shapes/WallRecords.h>
#include <blendiny/World/Points.h>

#include <eacp/Core/Maths/Vec.h>

#include <optional>
#include <string>
#include <variant>

namespace blendiny::Landmarks
{
// One side of a tier.
struct Face
{
    // A party wall is blank.
    Shapes::Frontage frontage = Shapes::Frontage::openSide;

    // The number of windows in each vertical strip, along the edge. Without any,
    // the windows are spread evenly.
    eacp::Vector<int> strips {};

    // The glass of a curtain wall, in place of the tier's.
    std::optional<int> finish {};

    // Walls of another kind, in place of the tier's and of `finish`.
    std::optional<Shapes::BuildingLook> look {};
};

// An upright prism, unless it has a topOutline. Heights are in metres above the
// terrain at the landmark's centre.
struct Tier
{
    float bottom = 0.f;
    float top = 0.f;

    int storeys = 1;

    // The landmark's storey at `bottom`, counted from 0.
    int firstStorey = 0;

    // The height of the storey at street level, or 0 on a tier that starts higher.
    float groundStoreyHeight = 0.f;

    // Local metres, wound so that (-dz, dx) along every edge points outwards.
    World::Ring outline {};

    // As in Shapes::Prism.
    World::Ring topOutline {};

    // One per edge of the outline. With a topOutline, one per triangle, and
    // without strips.
    eacp::Vector<Face> faces {};

    // A seed of 0 stands for the replaced building's.
    Shapes::BuildingLook look {};
    Shapes::SrgbColour wallColour {};
    Shapes::SrgbColour roofColour {};
};

// Round about the landmark's solids' axis, and closed at both ends.
struct Lathe
{
    struct Ring
    {
        bool operator==(const Ring&) const = default;

        float height = 0.f;
        float radius = 0.f;
    };

    // From the bottom up. One that ends where it starts, counter-clockwise with the
    // axis on its left, makes a hoop that is open in the middle.
    eacp::Vector<Ring> profile;

    int sides = 24;
};

// An upright plate that faces away from the solids' axis.
struct Slab
{
    struct Corner
    {
        float across = 0.f;
        float height = 0.f;
    };

    // Convex, and counter-clockwise seen from outside.
    eacp::Vector<Corner> outline {};

    // Metres from the axis to its back and its front. A back beyond the axis is
    // negative.
    float back = 0.f;
    float front = 0.f;
};

// A slab in the shape of a box, square to the solids' axis. Its middle is as a beam's
// end, and its size across, up and outwards.
Slab box(const eacp::Maths::Vec3& middle, const eacp::Maths::Vec3& size);

// A straight square bar. In its ends x is across, y the height and z outwards
// from the solids' axis.
struct Beam
{
    eacp::Maths::Vec3 from;
    eacp::Maths::Vec3 to;

    float thickness = 0.f;
};

// Two level rings, joined corner to corner. Its corners are metres from the
// solids' axis.
struct Frustum
{
    float bottom = 0.f;
    float top = 0.f;

    // Convex, wound as a tier's outline is, and with as many corners each. Those of
    // the upper one may coincide, down to the two ends of a line or a point.
    World::Ring lower;
    World::Ring upper;
};

// A section carried along a smooth path. Its ends are closed, unless the path is
// a ring.
struct Sweep
{
    struct Step
    {
        // Metres from the path, along a station's directions.
        float upwards = 0.f;
        float outwards = 0.f;

        // Of the surface from the step before, in place of the solid's.
        std::optional<Shapes::SrgbColour> colour {};
    };

    // Its point is as a beam's end. Both directions are of length 1, and
    // cross(upwards, outwards) points along the path.
    struct Station
    {
        eacp::Maths::Vec3 at;
        eacp::Maths::Vec3 upwards;
        eacp::Maths::Vec3 outwards;

        // Of the section.
        float scale = 1.f;
    };

    // Starts at the bottom of the back and goes round the front. The last step
    // joins the first.
    eacp::Vector<Step> section {};
    eacp::Vector<Station> path {};

    bool isRing = false;
};

// The upper half of an ellipse, its middle on the axis.
struct Arch
{
    // Radians from the top, positive to the right seen from outside.
    Slab::Corner at(float turn) const;

    float heightAt(float across) const;
    constexpr float springing() const { return top - rise; }

    float halfWidth = 0.f;
    float top = 0.f;
    float rise = 0.f;
};

// Two equal vaults that cross on the axis, over a square. Its four fronts have the
// arch's outline, down to a level foot.
struct CrossVault
{
    Arch arch;
    float foot = 0.f;

    // Edges along the arch.
    int steps = 24;
};

// A road or a path. Its sides and ends are upright, whatever its slope.
struct Deck
{
    struct Station
    {
        // As a beam's end, on the top.
        eacp::Maths::Vec3 at;

        // Metres to the right of that point, negative to its left.
        float left = 0.f;
        float right = 0.f;

        // The way the deck runs: radians to the right of -z, seen from above. In a
        // bend, halfway between the ways before and after.
        float heading = 0.f;
    };

    // No two in one place. Decks that share an end station meet without a gap.
    eacp::Vector<Station> path {};

    float depth = 0.f;

    // In place of the solid's.
    std::optional<Shapes::SrgbColour> top {};
    std::optional<Shapes::SrgbColour> underside {};
};

// An upright wall as a slab is, with one opening that reaches down to its foot.
struct Archway
{
    float left = 0.f;
    float right = 0.f;
    float foot = 0.f;
    float top = 0.f;

    // The head of the opening, from left to right and inside the wall. The opening's
    // sides are upright below its two ends.
    eacp::Vector<Slab::Corner> curve {};

    // As a slab's.
    float back = 0.f;
    float front = 0.f;
};

// A sign that shines alike in the sun and in the shade, before a case of the solid's
// colour. The case is `screenRim` wider than the picture on every side.
struct Screen
{
    Shapes::ScreenPicture picture;

    // Of the picture, placed as a beam's end is. It faces outwards.
    eacp::Maths::Vec3 middle;

    // Metres. That of a bent one is measured along the picture.
    float width = 0.f;
    float height = 0.f;

    // From the picture to the back of the case.
    float depth = 0.35f;

    // Above 0, the picture bends round an upright axis this far behind its middle. A
    // width of a whole turn closes the drum.
    float bendRadius = 0.f;
};

inline constexpr auto screenRim = 0.16f;

// A part that is no upright prism. Its heights are a tier's.
struct Solid
{
    std::variant<Lathe,
                 Slab,
                 Beam,
                 Frustum,
                 Sweep,
                 CrossVault,
                 Deck,
                 Archway,
                 Loft,
                 Screen>
        shape;
    Shapes::SrgbColour colour {};

    // Spread evenly around the axis.
    int copies = 1;

    // Radians from downtown towards east.
    float firstTurn = 0.f;

    // Shiny, and mirrors the sky. For what stands high above the streets.
    bool isMetal = false;
};

// Places local points: +x is east along the street grid and +z is downtown.
struct Frame
{
    World::PointXZ toWorld(World::PointXZ local) const;

    World::PointXZ centre;

    // Radians.
    float turn = 0.f;
};

// Solids around an upright axis of their own, drawn alike at every place.
struct SolidGroup
{
    // Each has the axis at its centre, a local point of the landmark, and is turned
    // from the landmark's frame.
    eacp::Vector<Frame> places {};

    eacp::Vector<Solid> solids {};
};

// Replaces what the city's data says about a building, or adds to it.
struct Landmark
{
    bool replacesBuilding() const
    {
        return !keepsBuilding && !(tiers.empty() && solids.empty());
    }

    std::string name {};

    // New York City's Building Identification Numbers. The tiers are drawn with the
    // first.
    eacp::Vector<int> bins {};

    struct Size
    {
        float height = 0.f;
        int floors = 1;
    };

    std::optional<Size> correctedSize {};

    // The city's own building stays, with its roof and as solid as it was, and the
    // solids are added to it. For a landmark without tiers.
    bool keepsBuilding = false;

    // Drawn in place of the building where there are any.
    Frame frame {};
    eacp::Vector<Tier> tiers {};

    // Drawn with the tiers, alone in place of the building, or on the building that
    // is kept. Their axis is upright, at a local point.
    World::PointXZ solidsAxis {};
    eacp::Vector<Solid> solids {};

    // Drawn with the solids, but not around their axis.
    eacp::Vector<SolidGroup> solidGroups {};

    // Around the solids' axis too, with a tier's heights.
    eacp::Vector<ThinBar> thinBars {};

    // Local rings that stop walkers, and cars even on a road, in place of the
    // surveyed outlines of all its bins. Empty to keep those.
    eacp::Vector<World::Ring> streetWalls {};

    // Convex local rings of stone ground, drawn and walked on. See addPaving().
    eacp::Vector<World::Ring> paving {};
};
} // namespace blendiny::Landmarks
