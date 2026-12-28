#pragma once

#include <blendiny/Render/CarInstance.h>
#include <blendiny/View/CarCamera.h>

#include <optional>

// The player's car as CarRenderer draws it. Its wheels turn with the distance it has
// driven since the last call.
class CarBody
{
public:
    // Call once per frame.
    blendiny::Render::CarInstance follow(const blendiny::Movement::Car& car,
                                         const blendiny::View::CarStance& stance);

    // When there is no car any more.
    void takeAway() { lastPose.reset(); }

private:
    void rollWheelsTo(const blendiny::Movement::CarPose& pose);

    std::optional<blendiny::Movement::CarPose> lastPose;

    // Radians, below a full turn.
    double wheelTurn = 0.0;
};
