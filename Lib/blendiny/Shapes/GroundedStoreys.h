#pragma once

namespace blendiny::Shapes
{
// The storeys of a wall that stands on the ground. Lengths are in metres.
struct GroundedStoreys
{
    GroundedStoreys(float base,
                    float height,
                    float groundStoreyHeight,
                    int numStoreys);

    // The ground storey takes up the slope, so that the storeys above it meet at
    // the corners. A steep slope buries whole storeys or shows more of them.
    void startAtKerb(float kerb);

    // Above sea level.
    float floorY = 0.f;

    float rise = 0.f;
    float firstStorey = 0.f;
    int floors = 1;
};
} // namespace blendiny::Shapes
