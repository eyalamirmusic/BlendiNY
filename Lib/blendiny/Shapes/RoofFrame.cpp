#include "RoofFrame.h"

#include "Rings.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Shapes
{
namespace
{
// The random numbers and the search for a place are from city/roofs.js in
// Blendi's Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto smallestRoofArea = 18.0;
constexpr auto shortestRoofSide = 2.36;

std::uint32_t roofHash(std::uint32_t value)
{
    value = (value ^ (value >> 16)) * 0x7feb352du;
    value = (value ^ (value >> 15)) * 0x846ca68bu;
    return value ^ (value >> 16);
}

double fraction(double value)
{
    return value - std::floor(value);
}

struct RoofRectangle
{
    explicit RoofRectangle(const RoofSpot& spot, double margin = 0.0)
        : centre(spot.centre)
        , halfWidth(spot.width * 0.5 + margin)
        , halfDepth(spot.depth * 0.5 + margin)
    {
    }

    bool overlaps(const RoofRectangle& other) const
    {
        return std::abs(centre.x - other.centre.x) < halfWidth + other.halfWidth
               && std::abs(centre.z - other.centre.z) < halfDepth + other.halfDepth;
    }

    bool touches(RoofPoint from, RoofPoint to) const
    {
        from = {from.x - centre.x, from.z - centre.z};
        to = {to.x - centre.x, to.z - centre.z};

        if (std::min(from.x, to.x) > halfWidth || std::max(from.x, to.x) < -halfWidth
            || std::min(from.z, to.z) > halfDepth
            || std::max(from.z, to.z) < -halfDepth)
            return false;

        constexpr auto tolerance = 1e-7;
        auto distance = std::abs(from.x * to.z - from.z * to.x);
        auto reach = halfWidth * std::abs(to.z - from.z)
                     + halfDepth * std::abs(to.x - from.x);

        return distance <= reach + tolerance;
    }

    RoofPoint centre;
    double halfWidth = 0.0;
    double halfDepth = 0.0;
};

enum class RoofSide
{
    inside,
    outside,
    across
};

RoofSide sideOf(const eacp::Vector<RoofPoint>& outline,
                const RoofRectangle& rectangle)
{
    auto [x, z] = rectangle.centre;
    auto isCentreInside = false;

    for (auto index = 0; index < outline.size(); ++index)
    {
        auto from = outline[index];
        auto to = outline[(index + 1) % outline.size()];

        if (rectangle.touches(from, to))
            return RoofSide::across;

        if ((from.z > z) != (to.z > z)
            && x < from.x + (to.x - from.x) * (z - from.z) / (to.z - from.z))
            isCentreInside = !isCentreInside;
    }

    return isCentreInside ? RoofSide::inside : RoofSide::outside;
}

// Proportions of the way across the roof.
RoofPoint triedPlace(RoofItem item, std::uint32_t random, int attempt)
{
    constexpr auto randomRange = 4294967296.0;
    constexpr auto shortRange = 65536.0;

    auto across = random / randomRange;
    auto along = (random & 0xffffu) / shortRange;

    if (attempt == 0)
    {
        auto start = item == RoofItem::firstTank ? 0.23 : 0.19;
        return {start + 0.23 * across, 0.18 + 0.64 * along};
    }

    return {fraction(across + attempt * 0.754877666),
            fraction(along + attempt * 0.56984029)};
}
} // namespace

std::uint32_t roofSeedOf(int bin)
{
    return roofHash((std::uint32_t) bin);
}

std::optional<RoofFrame> RoofFrame::of(const Prism& prism, std::uint32_t seed)
{
    auto& ring = prism.outline;

    if (ring.size() < 3)
        return {};

    auto frame = RoofFrame {};
    frame.seed = seed;
    frame.outlineArea = std::abs(twiceSignedArea(ring)) * 0.5;
    frame.origin = ring[0];

    if (frame.outlineArea < smallestRoofArea)
        return {};

    auto longest = 0.0;

    for (auto index = 0; index < ring.size(); ++index)
    {
        auto from = ring[index];
        auto to = ring[(index + 1) % ring.size()];
        auto x = (double) to.x - from.x;
        auto z = (double) to.z - from.z;
        auto length = std::hypot(x, z);

        if (length > longest)
        {
            longest = length;
            frame.axis = {x / length, z / length};
        }
    }

    frame.outline = frame.toFrame(ring);

    auto [left, right] = std::ranges::minmax(frame.outline, {}, &RoofPoint::x);
    auto [back, front] = std::ranges::minmax(frame.outline, {}, &RoofPoint::z);
    frame.lowest = {left.x, back.z};
    frame.highest = {right.x, front.z};

    if (std::min(right.x - left.x, front.z - back.z) < shortestRoofSide)
        return {};

    for (auto& hole: prism.holes)
        frame.block(hole);

    return frame;
}

void RoofFrame::block(const World::Ring& blocked)
{
    obstacles.add(toFrame(blocked));
}

std::optional<RoofSpot> RoofFrame::place(RoofItem item, double width, double depth)
{
    constexpr auto randomStep = 167u;

    auto freeWidth = highest.x - lowest.x - width - 2.0 * margin;
    auto freeDepth = highest.z - lowest.z - depth - 2.0 * margin;

    if (freeWidth < 0.0 || freeDepth < 0.0)
        return {};

    auto random = roofHash(seed + (std::uint32_t) item * randomStep);
    auto numAttempts = item == RoofItem::firstTank ? 35 : 15;

    for (auto attempt = 0; attempt < numAttempts; ++attempt)
    {
        auto tried = triedPlace(item, random, attempt);
        auto spot = RoofSpot {
            .centre = {lowest.x + margin + width * 0.5 + tried.x * freeWidth,
                       lowest.z + margin + depth * 0.5 + tried.z * freeDepth},
            .width = width,
            .depth = depth};

        if (isFree(spot))
            return taken.add(spot);
    }

    return {};
}

bool RoofFrame::isFree(const RoofSpot& spot) const
{
    auto rectangle = RoofRectangle {spot, margin};

    auto isTaken = [&](const RoofSpot& other)
    { return rectangle.overlaps(RoofRectangle {other, margin}); };

    auto isInTheWay = [&](const Outline& obstacle)
    { return sideOf(obstacle, rectangle) != RoofSide::outside; };

    return std::ranges::none_of(taken, isTaken)
           && sideOf(outline, rectangle) == RoofSide::inside
           && std::ranges::none_of(obstacles, isInTheWay);
}

RoofPoint RoofFrame::toFrame(World::PointXZ point) const
{
    auto x = (double) point.x - origin.x;
    auto z = (double) point.z - origin.z;
    return {x * axis.x + z * axis.z, z * axis.x - x * axis.z};
}

RoofFrame::Outline RoofFrame::toFrame(const World::Ring& ring) const
{
    auto points = Outline {};
    points.reserve(ring.size());

    for (auto point: ring)
        points.add(toFrame(point));

    return points;
}

World::PointXZ RoofFrame::toWorld(RoofPoint point) const
{
    return {(float) (origin.x + point.x * axis.x - point.z * axis.z),
            (float) (origin.z + point.x * axis.z + point.z * axis.x)};
}
} // namespace blendiny::Shapes
