#pragma once

#include "FlyingCamera.h"

#include <blendiny/World/Terrain.h>

#include <optional>

namespace blendiny::View
{
// One frame of input, free of any window or device.
struct FlightInput
{
    // -1 to 1 each: x right, y straight up and z forward over the map, whatever
    // the pitch.
    Vec3 move;

    bool fast = false;
    float seconds = 0.f;
};

// Moves a camera through the air, faster the higher it is. Without a terrain the
// ground is at sea level.
class Flight
{
public:
    // Starts a short climb to a view over the city, from where the camera is.
    void takeOff(const FlyingCamera& camera, const World::Terrain* terrain);

    // The climb tilts the view down until this is called.
    void keepPitch();

    void update(FlyingCamera& camera,
                const FlightInput& input,
                const World::Terrain* terrain);

private:
    struct Climb
    {
        float startHeight = 0.f;
        float endHeight = 0.f;
        float startPitch = 0.f;
        float endPitch = 0.f;
        float progress = 0.f;
        bool tilts = true;
    };

    void climbOn(FlyingCamera& camera, const FlightInput& input);

    std::optional<Climb> climb;

    // From 0 to 1, following the fast key smoothly.
    float boost = 0.f;
};
} // namespace blendiny::View
