#pragma once

#include "Landmark.h"

// What the towers made of plain tiers share.
namespace blendiny::Landmarks::Towers
{
constexpr auto gridTurn = 0.062747f;

constexpr auto olderOfficeWalls = 4;
constexpr auto midCenturyWalls = 6;
constexpr auto curtainWalls = 7;

struct Storeys
{
    float height = 4.f;
    float atStreetLevel = 6.f;
};

// Any winding, as a tier's outline needs it.
World::Ring wound(World::Ring ring);

World::Ring block(float west, float north, float east, float south);
World::Ring centredBlock(World::PointXZ centre, float width, float depth);

Shapes::BuildingLook glassWalls(int finish, int tint = 28);

// Stacks tiers that share their walls and the height of their storeys.
struct Stack
{
    // The reference lives until the next tier is added.
    Tier& add(World::Ring outline, float bottom, float top);

    // The corners of both rings pair up.
    Tier& addLeaning(World::Ring lower, World::Ring upper, float bottom, float top);

    int numStoreysIn(float height) const;

    Shapes::BuildingLook look;
    Storeys storeys;
    eacp::Vector<Tier> tiers {};
};

void makeBlank(Tier& tier, Shapes::SrgbColour colour);

// Its centre is measured from the solids' axis.
Solid blockBetween(World::PointXZ centre,
                   float width,
                   float depth,
                   float bottom,
                   float top,
                   Shapes::SrgbColour colour);

// Closes the open underside of a tier that reaches out over the one below. Its
// outline is measured from the solids' axis.
Solid soffit(World::Ring outline, float height, Shapes::SrgbColour colour);
} // namespace blendiny::Landmarks::Towers
