#include "FlightKeys.h"

#include <eacp/Graphics/Graphics/Keyboard.h>

#include <algorithm>

float climbFrom(const HeldKeys& keys)
{
    using namespace eacp::Graphics;

    auto held = [&](std::uint16_t key) { return keys.isDown(key) ? 1.f : 0.f; };

    auto up = held(KeyCode::Space) + held(KeyCode::E);
    auto down =
        held(KeyCode::Q) + held(KeyCode::Control) + held(KeyCode::RightControl);

    return std::clamp(up - down, -1.f, 1.f);
}
