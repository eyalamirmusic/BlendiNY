#include "CrossingWalkersCommon.h"

#include <chrono>
#include <cstdio>

using namespace blendiny::Pedestrians;
using namespace PedestriansTests;
using blendiny::World::PointXZ;

namespace
{
using Clock = std::chrono::steady_clock;

double millisecondsSince(Clock::time_point start)
{
    return std::chrono::duration<double, std::milli> {Clock::now() - start}.count();
}

void reportTimes(PointXZ viewer)
{
    constexpr auto numFrames = 60 * 88;
    auto people = CrossingWalkers {cityCrossings(), sohoWorld().getTerrain()};

    auto start = Clock::now();
    people.update(viewer, 0.0);
    std::printf("the first update: %.2f ms\n", millisecondsSince(start));

    auto longest = 0.0;
    start = Clock::now();

    for (auto frame = 1; frame <= numFrames; ++frame)
    {
        auto frameStart = Clock::now();
        people.update(viewer, frame / 60.0);
        longest = std::max(longest, millisecondsSince(frameStart));
    }

    std::printf("a frame, 60 a second: %.2f us, at most %.2f us\n",
                millisecondsSince(start) * 1000.0 / numFrames,
                longest * 1000.0);
}

void reportCrossingsNear(PointXZ viewer)
{
    for (auto index: cityCrossings().crossingsNear(viewer, 67.0))
    {
        auto& crossing = cityCrossings()[index];
        std::printf("a crossing at x %.1f z %.1f, along %.2f %.2f, %.1f m wide, %d "
                    "paths\n",
                    crossing.centre.x,
                    crossing.centre.z,
                    crossing.along.x,
                    crossing.along.z,
                    crossing.roadEnd - crossing.roadStart,
                    crossing.paths.size());
    }
}

void reportMeetingsOnSidewalks(const char* name, PointXZ viewer)
{
    auto meetings = watchMeetings(viewer, 300.0);
    std::printf(
        "%s, 300 s: walkers touch people at crossings in %d steps, %d of them "
        "waiting; on their lines %d and %d; %d steps off the sidewalk\n",
        name,
        meetings.numTouching,
        meetings.numTouchingWaiting,
        meetings.numTouchingOnLines,
        meetings.numTouchingWaitingOnLines,
        meetings.numOffSidewalk);
}

void reportManners()
{
    constexpr auto stride = 20;
    auto watch = CrossingWatch {};
    auto numPlaces = 0;

    for (auto index = 0; index < cityCrossings().getCrossings().size();
         index += stride, ++numPlaces)
        watch.run(cityCrossings()[index].centre.rounded(),
                  blendiny::Traffic::signalCycleSeconds);

    std::printf(
        "at %d places: %d set off, %d late, %d steps on the road after the "
        "yellow, the last after %.1f s, nearest in a lane %.3f m, at most %d "
        "people\n",
        numPlaces,
        watch.numSetOff,
        watch.numSetOffLate,
        watch.numCaughtOnRoad,
        watch.latestOnRoad,
        watch.nearestInLane,
        watch.most);
}
} // namespace

int main()
{
    constexpr auto midtown = PointXZ {-700.f, -3900.f};
    constexpr auto greeneAndSpring = PointXZ {0.f, -154.f};

    reportCrossingsNear(midtown);
    reportTimes(midtown);
    reportManners();
    reportMeetingsOnSidewalks("midtown", midtown);
    reportMeetingsOnSidewalks("SoHo", greeneAndSpring);
}
