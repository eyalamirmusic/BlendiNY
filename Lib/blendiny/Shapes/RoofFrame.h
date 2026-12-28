#pragma once

#include "BuildingPrisms.h"

#include <cstdint>
#include <optional>

namespace blendiny::Shapes
{
// Blendi's random number for one building's roof, which depends only on its BIN.
std::uint32_t roofSeedOf(int bin);

// Metres along and across the roof's longest edge.
struct RoofPoint
{
    double x = 0.0;
    double z = 0.0;
};

struct RoofSpot
{
    RoofPoint centre;

    // Metres along the frame's x and z.
    double width = 0.0;
    double depth = 0.0;
};

// Picks where the search for an item's place starts.
enum class RoofItem
{
    firstTank = 0,
    secondTank = 8
};

// A roof laid out along its longest edge, and what already stands on it.
class RoofFrame
{
public:
    // Kept clear around every item.
    static constexpr auto margin = 0.38;

    // Empty for a roof too small to put anything on.
    static std::optional<RoofFrame> of(const Prism& prism, std::uint32_t seed);

    // Keeps later items off everything within `outline`, in world metres.
    void block(const World::Ring& outline);

    // Keeps later items off the spot it returns. Empty when no tried place is
    // free.
    std::optional<RoofSpot> place(RoofItem item, double width, double depth);

    World::PointXZ toWorld(RoofPoint point) const;

    // Square metres, courtyards included.
    double area() const { return outlineArea; }

private:
    using Outline = eacp::Vector<RoofPoint>;

    RoofPoint toFrame(World::PointXZ point) const;
    Outline toFrame(const World::Ring& ring) const;
    bool isFree(const RoofSpot& spot) const;

    World::PointXZ origin;
    RoofPoint axis {1.0, 0.0};

    RoofPoint lowest;
    RoofPoint highest;

    Outline outline;
    eacp::Vector<Outline> obstacles;
    eacp::Vector<RoofSpot> taken;

    double outlineArea = 0.0;
    std::uint32_t seed = 0;
};
} // namespace blendiny::Shapes
