#include <FlightKeys.h>

#include <eacp/Graphics/Graphics/Keyboard.h>

#include <NanoTest/NanoTest.h>

#include <initializer_list>

using namespace nano;

namespace FlightKeysTests
{
using namespace eacp::Graphics;

float climbHolding(std::initializer_list<std::uint16_t> keys)
{
    auto queue = GameInputQueue {GameInputQueue::defaultCapacity};

    for (auto key: keys)
        queue.keyChanged(key, true, 0.0);

    auto held = HeldKeys {};
    held.update(queue.snapshot(0.0));
    return climbFrom(held);
}

auto tFlightUp = test("FlightKeys/spaceAndEGoUp") = []
{
    check(climbHolding({KeyCode::Space}) == 1.f);
    check(climbHolding({KeyCode::E}) == 1.f);
    check(climbHolding({KeyCode::Space, KeyCode::E}) == 1.f);
};

auto tFlightDown = test("FlightKeys/qAndBothControlsGoDown") = []
{
    check(climbHolding({KeyCode::Q}) == -1.f);
    check(climbHolding({KeyCode::Control}) == -1.f);
    check(climbHolding({KeyCode::RightControl}) == -1.f);
    check(climbHolding({KeyCode::Q, KeyCode::Control}) == -1.f);
};

auto tFlightLevel = test("FlightKeys/oppositeKeysAndOtherKeysStayLevel") = []
{
    check(climbHolding({}) == 0.f);
    check(climbHolding({KeyCode::Space, KeyCode::Control}) == 0.f);
    check(climbHolding({KeyCode::W, KeyCode::Shift}) == 0.f);
};
} // namespace FlightKeysTests
