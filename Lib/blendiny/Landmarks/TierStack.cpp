#include "TierStack.h"

#include <blendiny/Shapes/Rings.h>

#include <algorithm>
#include <cmath>

namespace blendiny::Landmarks::Towers
{
World::Ring wound(World::Ring ring)
{
    if (Shapes::twiceSignedArea(ring) > 0.0)
        std::ranges::reverse(ring);

    return ring;
}

World::Ring block(float west, float north, float east, float south)
{
    return {{west, south}, {east, south}, {east, north}, {west, north}};
}

World::Ring centredBlock(World::PointXZ centre, float width, float depth)
{
    return block(centre.x - width * 0.5f,
                 centre.z - depth * 0.5f,
                 centre.x + width * 0.5f,
                 centre.z + depth * 0.5f);
}

Shapes::BuildingLook glassWalls(int finish, int tint)
{
    return {.type = curtainWalls, .tint = tint, .finish = finish};
}

Tier& Stack::add(World::Ring outline, float bottom, float top)
{
    auto& tier = tiers.create();
    tier.bottom = bottom;
    tier.top = top;
    tier.outline = wound(std::move(outline));
    tier.look = look;
    tier.wallColour = Shapes::wallColourOf(look);
    tier.roofColour = {0x62, 0x69, 0x6b};

    auto isOnGround = bottom == 0.f;
    auto numFaces = tier.outline.size();
    tier.faces.resize(numFaces);

    for (auto& face: tier.faces)
        face.frontage =
            isOnGround ? Shapes::Frontage::street : Shapes::Frontage::openSide;

    if (isOnGround)
    {
        tier.groundStoreyHeight = std::min(storeys.atStreetLevel, top);
        tier.storeys = 1 + numStoreysIn(top - tier.groundStoreyHeight);
    }
    else
    {
        tier.storeys = std::max(1, numStoreysIn(top - bottom));
        tier.firstStorey = numStoreysIn(bottom);
    }

    return tier;
}

Tier& Stack::addLeaning(World::Ring lower,
                        World::Ring upper,
                        float bottom,
                        float top)
{
    auto& tier = add(std::move(lower), bottom, top);
    tier.topOutline = wound(std::move(upper));
    tier.faces.resize(tier.outline.size() * 2);

    return tier;
}

int Stack::numStoreysIn(float height) const
{
    return (int) std::lround(height / storeys.height);
}

void makeBlank(Tier& tier, Shapes::SrgbColour colour)
{
    tier.wallColour = colour;

    for (auto& face: tier.faces)
        face.frontage = Shapes::Frontage::partyWall;
}

Solid blockBetween(World::PointXZ centre,
                   float width,
                   float depth,
                   float bottom,
                   float top,
                   Shapes::SrgbColour colour)
{
    auto plan = centredBlock(centre, width, depth);

    return {.shape =
                Frustum {.bottom = bottom, .top = top, .lower = plan, .upper = plan},
            .colour = colour};
}

Solid soffit(World::Ring outline, float height, Shapes::SrgbColour colour)
{
    constexpr auto thickness = 0.12f;

    return {.shape = Frustum {.bottom = height - thickness,
                              .top = height,
                              .lower = outline,
                              .upper = outline},
            .colour = colour};
}
} // namespace blendiny::Landmarks::Towers
