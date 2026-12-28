#pragma once

#include "RoofDetailMesh.h"
#include "RoofFrame.h"

namespace blendiny::Shapes
{
struct WaterTankSize
{
    // `roofSeed` is from roofSeedOf().
    static WaterTankSize of(std::uint32_t roofSeed);

    // Metres above the roof.
    float drumTop() const;
    float coneTop() const;

    // Metres. The legs hold up the drum, and the cone rests on it.
    float diameter = 0.f;
    float legHeight = 0.f;
};

struct WaterTank
{
    WaterTankSize size;

    // Metres above sea level.
    float roofHeight = 0.f;

    // The middle of the tank, and the corners of its square of legs.
    World::PointXZ centre;
    World::Ring legs;
};

// Up to two tanks, clear of each other and of everything in the frame's way.
eacp::Vector<WaterTank>
    placeWaterTanks(RoofFrame& roof, float roofHeight, int bin, int numTanks);

void addWaterTank(RoofDetailMesh& mesh, const WaterTank& tank, int bin);
} // namespace blendiny::Shapes
