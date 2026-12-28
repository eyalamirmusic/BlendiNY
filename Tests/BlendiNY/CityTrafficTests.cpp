#include "Common.h"

#include <CityTraffic.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

using namespace nano;

namespace CityTrafficTests
{
using namespace blendiny;
using Cars = eacp::Vector<Render::CarInstance>;

constexpr auto secondsPerFrame = 1.0 / 60.0;
constexpr auto roundingError = 1.0e-9;
constexpr auto midtown = World::PointXZ {-237.f, -3870.f};

Traffic::Viewer flyingOver(World::PointXZ point)
{
    auto ground = city()->getWorld().getTerrain().heightAt(point);
    return {.position = point, .eyeHeight = ground + 20.f};
}

bool areInTheSamePlaces(const Cars& a, const Cars& b)
{
    auto isSame =
        [](const Render::CarInstance& first, const Render::CarInstance& second)
    {
        return first.position.x == second.position.x
               && first.position.y == second.position.y
               && first.position.z == second.position.z;
    };

    return std::ranges::equal(a, b, isSame);
}

auto tClockStart = test("CityClock/startsAtAFixedTime") = []
{ check(CityClock {}.getSeconds() == CityClock::startSeconds); };

auto tClockFrames = test("CityClock/addsUpFrames") = []
{
    auto clock = CityClock {};

    for (auto frame = 0; frame < 60; ++frame)
        check(clock.advance(secondsPerFrame) == secondsPerFrame);

    auto passed = clock.getSeconds() - CityClock::startSeconds;
    check(std::abs(passed - 1.0) < roundingError);
};

auto tClockStall = test("CityClock/doesNotCatchUpAfterAStall") = []
{
    auto clock = CityClock {};

    check(clock.advance(3600.0) == CityClock::longestFrame);
    check(clock.getSeconds() == CityClock::startSeconds + CityClock::longestFrame);
    check(clock.advance(-1.0) == 0.0);
};

auto tTrafficOff = test("CityTraffic/hasNoCarsUntilStarted") = []
{
    auto traffic = CityTraffic {};
    traffic.simulate({}, 1.0);

    check(traffic.getCars().empty());

    auto passed = traffic.getClock().getSeconds() - CityClock::startSeconds;
    check(std::abs(passed - 1.0) < roundingError);
};

auto tTrafficRepeats = test("CityTraffic/repeatsExactly") = []
{
    auto first = CityTraffic {};
    auto second = CityTraffic {};
    first.start(city());
    second.start(city());

    auto viewer = flyingOver(midtown);
    first.simulate(viewer, 20.0);
    second.simulate(viewer, 20.0);

    check(first.getCars().size() > 50);
    check(areInTheSamePlaces(first.getCars(), second.getCars()));
};

auto tTrafficLamps = test("CityTraffic/drivesWithLampsOn") = []
{
    auto traffic = CityTraffic {};
    traffic.start(city());
    traffic.simulate(flyingOver(midtown), 0.0);

    auto hasLampsOn = [](const Render::CarInstance& car)
    { return (car.anglesAndState.values[3] & Render::CarState::lampsAreOn) != 0; };

    check(!traffic.getCars().empty());
    check(std::ranges::all_of(traffic.getCars(), hasLampsOn));
};

auto tTrafficStall = test("CityTraffic/doesNotCatchUpAfterAStall") = []
{
    auto stalled = CityTraffic {};
    auto steady = CityTraffic {};
    auto viewer = flyingOver(midtown);
    stalled.start(city());
    steady.start(city());
    stalled.simulate(viewer, 10.0);
    steady.simulate(viewer, 10.0);

    auto before = stalled.getCars();
    stalled.update(viewer, 0.0);
    check(areInTheSamePlaces(before, stalled.getCars()));

    stalled.update(viewer, 600.0);
    steady.update(viewer, CityClock::longestFrame);
    check(!areInTheSamePlaces(before, stalled.getCars()));
    check(areInTheSamePlaces(steady.getCars(), stalled.getCars()));
};
} // namespace CityTrafficTests
