#include "CrossingSoak.h"

#include <eacp/Core/Utils/Logging.h>

using namespace nano;
using namespace PedestriansTests;

namespace CrossingSoakTests
{
using blendiny::World::PointXZ;

constexpr auto cornersWithTurns =
    std::array {PointXZ {-2374.f, -12931.f}, PointXZ {-1684.f, -10718.f}};

auto tYield = test("CrossingSoak/carsLetPeopleCrossAndNoJunctionStaysBlocked") = []
{
    for (auto corner: cornersWithTurns)
    {
        auto soak = CrossingSoak {Yielding::On};
        soak.run(corner, 4.0 * blendiny::Traffic::signalCycleSeconds);

        eacp::LOG(soak.people.numSetOff,
                  " crossed, ",
                  soak.yielded.size(),
                  " cars yielded, the longest in a junction for ",
                  soak.longestBlock,
                  " s");

        check(soak.people.numSetOff > 30);
        check(!soak.yielded.empty());
        check(soak.touching.empty());

        check(soak.longestBlock < blendiny::Traffic::signalCycleSeconds);
        check(soak.cars.jams.empty());
        check(soak.cars.overlapsInJunctions.empty());
        check(soak.cars.overlapsOnRoads.empty());
        check(soak.cars.passedOnRed.empty());
        check(soak.cars.passedWithoutHold.empty());
        check(soak.cars.newInJunction.empty());
    }
};

auto tManners = test("CrossingSoak/peopleKeepToTheirSignalAmongCarsToo") = []
{
    auto soak = CrossingSoak {Yielding::On};
    soak.run(cornersWithTurns[0], 3.0 * blendiny::Traffic::signalCycleSeconds);

    check(soak.people.numSetOffLate == 0);
    check(soak.people.numCaughtOnRoad == 0);
    check(soak.people.numAppearedOnRoad == 0);
    check(soak.people.numBackwards == 0);
    check(soak.people.nearestInLane >= 0.5);
};

// When the traffic has driven for a while before the people come, some of them in the
// middle of the road.
int numLatePeopleTouched(PointXZ corner, double seconds, Yielding yielding)
{
    auto steps = (int) std::lround(seconds / CrossingSoak::stepSeconds);
    auto soak = CrossingSoak {yielding};

    for (auto count = 0; count < steps; ++count)
        soak.cars.step(corner);

    soak.people.numSteps = steps;
    soak.run(corner, 10.0);
    return soak.numTouched();
}

auto tLate = test("CrossingSoak/nobodyIsInFrontOfACarWhenThePeopleComeLate") = []
{
    constexpr auto cycle = blendiny::Traffic::signalCycleSeconds;
    auto numTouchedUnlessCarsYield = 0;

    for (auto corner: cornersWithTurns)
        for (auto seconds = 11.0; seconds < cycle; seconds += 11.0)
        {
            check(numLatePeopleTouched(corner, seconds, Yielding::On) == 0);
            numTouchedUnlessCarsYield +=
                numLatePeopleTouched(corner, seconds, Yielding::Off);
        }

    check(numTouchedUnlessCarsYield > 0);
};
} // namespace CrossingSoakTests
