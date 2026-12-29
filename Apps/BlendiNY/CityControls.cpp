#include "CityControls.h"

#include "FlightKeys.h"

#include <eacp/Graphics/Graphics/Keyboard.h>
#include <eacp/Graphics/View/View.h>

#include <algorithm>
#include <utility>

using namespace eacp::Graphics;
using blendiny::View::Driver;
using blendiny::View::DriverControls;
using blendiny::View::Player;
using blendiny::View::PlayerInput;

namespace
{
enum class TravelMode
{
    OnFoot,
    Flying,
    Driving
};

TravelMode travelModeOf(const Player& player, const Driver& driver)
{
    if (driver.isDriving())
        return TravelMode::Driving;

    return player.isWalking() ? TravelMode::OnFoot : TravelMode::Flying;
}
} // namespace

void CityControls::turnWheel(const MouseEvent& event, Driver& driver)
{
    constexpr auto notch = (float) blendiny::View::CarCamera::wheelPixelsPerNotch;
    auto browserPixels = -event.delta.y * (event.preciseScrolling ? 1.f : notch);

    if (driver.isDriving())
        driver.zoom(browserPixels);
    else
        pendingZoomPixels += browserPixels;
}

void CityControls::update(const GameInputFrame& keys,
                          const ControlsFrame& frame,
                          Player& player,
                          Driver& driver)
{
    heldKeys.update(keys);

    auto mode = travelModeOf(player, driver);
    auto dropKeysInNewMode = [&]
    {
        auto previous = std::exchange(mode, travelModeOf(player, driver));

        if (mode != previous)
            heldKeys.drop();
    };

    if (keys.wasPressed(KeyCode::F))
    {
        if (driver.isDriving())
            driver.takeOff(player);
        else
            player.update({.switchMode = true});
    }

    dropKeysInNewMode();
    driver.update(
        player, driverControls(keys, frame, driver.isDriving()), frame.movingCars);
    dropKeysInNewMode();

    auto input = playerInput(keys, frame);

    if (!driver.isDriving())
        player.update(input, frame.crowd);
}

PlayerInput CityControls::playerInput(const GameInputFrame& keys,
                                      const ControlsFrame& frame)
{
    auto axis = [&](std::uint16_t positive, std::uint16_t negative)
    {
        return (float) heldKeys.isDown(positive) - (float) heldKeys.isDown(negative);
    };

    auto forward =
        axis(KeyCode::W, KeyCode::S) + axis(KeyCode::UpArrow, KeyCode::DownArrow);

    auto input = PlayerInput {};
    input.move = {axis(KeyCode::D, KeyCode::A),
                  climbFrom(heldKeys),
                  std::clamp(forward, -1.f, 1.f)};

    if (frame.isMouseLocked)
        input.look = {keys.mouseDelta().x, keys.mouseDelta().y};

    input.turn = axis(KeyCode::RightArrow, KeyCode::LeftArrow);
    input.zoomWheelPixels = std::exchange(pendingZoomPixels, 0.f);
    input.fast =
        heldKeys.isDown(KeyCode::Shift) || heldKeys.isDown(KeyCode::RightShift);
    input.jump = heldKeys.isDown(KeyCode::Space) || keys.wasPressed(KeyCode::Space);
    input.seconds = frame.seconds;

    return input;
}

DriverControls CityControls::driverControls(const GameInputFrame& keys,
                                            const ControlsFrame& frame,
                                            bool isDriving) const
{
    auto isEitherDown = [&](std::uint16_t letter, std::uint16_t arrow)
    { return heldKeys.isDown(letter) || heldKeys.isDown(arrow); };

    auto axis = [](bool positive, bool negative)
    { return (double) positive - (double) negative; };

    auto controls = DriverControls {};
    controls.pedals = axis(isEitherDown(KeyCode::W, KeyCode::UpArrow),
                           isEitherDown(KeyCode::S, KeyCode::DownArrow));
    controls.steering = axis(isEitherDown(KeyCode::D, KeyCode::RightArrow),
                             isEitherDown(KeyCode::A, KeyCode::LeftArrow));
    controls.handbrake = heldKeys.isDown(KeyCode::Space);
    controls.lookBack = heldKeys.isDown(KeyCode::X);
    controls.showNextView = keys.wasPressed(KeyCode::C);
    controls.getInOrOut =
        keys.wasPressed(KeyCode::V) || (isDriving && keys.wasPressed(KeyCode::E));
    controls.seconds = frame.seconds;

    if (frame.isMouseLocked)
        controls.look = {keys.mouseDelta().x, keys.mouseDelta().y};

    return controls;
}
