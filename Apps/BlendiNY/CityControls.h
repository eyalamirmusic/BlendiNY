#pragma once

#include "HeldKeys.h"

#include <blendiny/View/Driver.h>

#include <eacp/Graphics/Primitives/Primitives.h>

#include <span>

namespace eacp::Graphics
{
struct MouseEvent;
}

// What the player and their car meet in one frame.
struct ControlsFrame
{
    bool isMouseLocked = false;
    float seconds = 0.f;
    std::span<const blendiny::Movement::Body> movingCars;

    // Null when there are no people.
    blendiny::Movement::Crowd* crowd = nullptr;
};

// Moves the player and their car by keys, mouse and wheel. Taking off, landing and
// getting in or out drop the keys that are held.
class CityControls
{
public:
    // Zooms the car's camera while driving and the player's view otherwise.
    void turnWheel(const eacp::Graphics::MouseEvent& event,
                   blendiny::View::Driver& driver);

    void update(const eacp::Graphics::GameInputFrame& keys,
                const ControlsFrame& frame,
                blendiny::View::Player& player,
                blendiny::View::Driver& driver);

private:
    blendiny::View::PlayerInput
        playerInput(const eacp::Graphics::GameInputFrame& keys,
                    const ControlsFrame& frame);
    blendiny::View::DriverControls
        driverControls(const eacp::Graphics::GameInputFrame& keys,
                       const ControlsFrame& frame,
                       bool isDriving) const;

    HeldKeys heldKeys;
    float pendingZoomPixels = 0.f;
};
