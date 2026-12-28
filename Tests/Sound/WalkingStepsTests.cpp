#include <blendiny/Sound/WalkingSteps.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <memory>

using namespace nano;
using namespace blendiny::Sound;

namespace WalkingStepsTests
{
constexpr auto seed = std::uint32_t {4711};
constexpr auto frameSeconds = 1.f / 60.f;
constexpr auto strollSpeed = 2.25;
constexpr auto sprintSpeed = 5.9;

struct Pedestrian
{
    std::optional<OneShot> advance(double speed)
    {
        walk.metresWalked += speed * frameSeconds;
        return steps.advance(frameSeconds, walk);
    }

    // Where each step falls, in metres.
    eacp::Vector<double> stepsOver(double metres, double speed)
    {
        auto places = eacp::Vector<double> {};
        auto end = walk.metresWalked + metres;

        while (walk.metresWalked < end)
            if (advance(speed))
                places.add(walk.metresWalked);

        return places;
    }

    std::shared_ptr<const CityClips> clips = std::make_shared<const CityClips>();
    WalkingSteps steps {clips, seed};
    Walk walk;
};

auto tStroll = test("WalkingSteps/oneStepPer714MillimetresWhileWalking") = []
{
    auto pedestrian = Pedestrian {};
    pedestrian.advance(0.0);
    auto places = pedestrian.stepsOver(100.0, strollSpeed);

    check(places.size() == 140);

    for (auto index = 0; index < places.size(); ++index)
    {
        auto late = places[index] - (index + 1) * WalkingSteps::metresPerStep;
        check(late > -1e-9 && late <= strollSpeed * frameSeconds + 1e-9);
    }
};

auto tSprint = test("WalkingSteps/runningLengthensTheStrideNotTheRhythm") = []
{
    auto pedestrian = Pedestrian {};
    pedestrian.advance(0.0);
    auto places = pedestrian.stepsOver(100.0, sprintSpeed);
    auto shortest = sprintSpeed * WalkingSteps::leastSecondsApart;

    for (auto index = 1; index < places.size(); ++index)
    {
        auto stride = places[index] - places[index - 1];
        check(stride >= shortest - 1e-4);
        check(stride <= shortest + sprintSpeed * frameSeconds + 1e-4);
    }

    check(places.size() > 85 && places.size() < 98);
};

auto tStopping = test("WalkingSteps/stoppingAfterARunAddsNoShortStep") = []
{
    constexpr auto metresPerFrame = sprintSpeed * frameSeconds;

    for (auto numRunningFrames = 60; numRunningFrames < 120; ++numRunningFrames)
    {
        auto pedestrian = Pedestrian {};
        auto metresAtStep = 0.0;

        for (auto frame = 0; frame < numRunningFrames; ++frame)
            if (pedestrian.advance(sprintSpeed))
                metresAtStep = pedestrian.walk.metresWalked;

        auto metresSinceStep = pedestrian.walk.metresWalked - metresAtStep;

        for (auto frame = 0; frame < 60; ++frame)
            if (pedestrian.advance(0.0))
                check(metresSinceStep
                      >= WalkingSteps::metresPerStep - metresPerFrame - 1e-6);
    }
};

auto tStanding = test("WalkingSteps/standingStillIsSilent") = []
{
    auto pedestrian = Pedestrian {};
    pedestrian.stepsOver(10.0, strollSpeed);

    for (auto frame = 0; frame < 600; ++frame)
        check(!pedestrian.advance(0.0));
};

auto tAirborne = test("WalkingSteps/noneInTheAirAndAWholeStepAfterLanding") = []
{
    auto pedestrian = Pedestrian {};
    pedestrian.advance(0.0);
    pedestrian.walk.isAirborne = true;
    check(pedestrian.stepsOver(20.0, sprintSpeed).empty());

    pedestrian.walk.isAirborne = false;
    auto landing = pedestrian.walk.metresWalked;
    auto places = pedestrian.stepsOver(3.0, strollSpeed);
    check(!places.empty());
    check(places[0] - landing >= WalkingSteps::metresPerStep - 1e-9);
};

auto tLeaving = test("WalkingSteps/aNewWalkStartsWithAWholeStep") = []
{
    auto pedestrian = Pedestrian {};
    pedestrian.stepsOver(5.5, strollSpeed);

    check(!pedestrian.steps.advance(1.f, {}));

    pedestrian.walk.metresWalked = 100.0;
    check(!pedestrian.advance(0.0));
    check(pedestrian.stepsOver(0.65, strollSpeed).empty());

    pedestrian.walk.metresWalked = 0.0;
    check(!pedestrian.advance(0.0));
    check(pedestrian.stepsOver(0.65, strollSpeed).empty());

    pedestrian.steps.restart();
    check(pedestrian.stepsOver(0.65, strollSpeed).empty());
};

auto tFeet = test("WalkingSteps/leftAndRightTakeTurns") = []
{
    auto pedestrian = Pedestrian {};
    auto lastPan = 0.f;
    auto numSteps = 0;

    while (numSteps < 200)
    {
        auto step = pedestrian.advance(strollSpeed);

        if (!step)
            continue;

        auto& settings = step->settings;
        check(std::abs(settings.pan) == .157f);
        check(settings.pan * lastPan <= 0.f);
        check(settings.gain >= .412f && settings.gain <= .479f);
        check(settings.speed >= .909f && settings.speed <= 1.068f);
        check(step->bus == Bus::Room);

        lastPan = settings.pan;
        ++numSteps;
    }
};

auto tUnderfoot = test("WalkingSteps/theGroundPicksTheClip") = []
{
    auto pedestrian = Pedestrian {};

    for (auto clip: {&Footsteps::road, &Footsteps::grass, &Footsteps::wood})
    {
        pedestrian.walk.underfoot = clip;
        auto step = std::optional<OneShot> {};

        while (!step)
            step = pedestrian.advance(strollSpeed);

        check(step->clip.get() == &(pedestrian.clips->footsteps.*clip));
    }
};
} // namespace WalkingStepsTests
