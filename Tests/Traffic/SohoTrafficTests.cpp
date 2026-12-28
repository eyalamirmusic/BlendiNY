#include "TrafficSoak.h"

#include <eacp/Core/Utils/Logging.h>

#include <set>

using namespace nano;
using namespace blendiny::Traffic;

namespace SohoTrafficTests
{
using blendiny::World::PointXZ;
using blendiny::World::SohoLanes;
using TrafficTests::TrafficSoak;

constexpr auto greeneStreet = PointXZ {0.f, -73.2f};

// Which of SoHo's streets each vehicle came in on, and which were driven to the end.
struct Crossings
{
    void note(const TrafficSoak& soak)
    {
        auto& fleet = soak.traffic.getFleet();

        for (auto index = 0; index < fleet.size(); ++index)
        {
            auto number = fleet[index].number;
            auto& road = soak.graph()[fleet[index].place.road];

            if (soho.entries.contains(road.id))
                entryOf[number] = road.id;

            if (exits.contains(road.id) && entryOf.contains(number))
                crossed.insert(entryOf[number]);
        }
    }

    static std::set<int> exitsOf(const SohoLanes& soho)
    {
        auto ids = std::set<int> {};

        for (auto& lane: soho.lanes)
            if (*lane.next < soho.lanes.front().id)
                ids.insert(*lane.next);

        return ids;
    }

    SohoLanes soho = SohoLanes::create();
    std::set<int> exits = exitsOf(soho);
    std::map<int, int> entryOf;
    std::set<int> crossed;
};

// LongTrafficSoak stays here for longer.
auto tSoak = test("SohoTraffic/crossesOnEveryStreetWithoutAMistake") = []
{
    constexpr auto numCycles = 4;
    auto soak = TrafficSoak {};
    auto crossings = Crossings {};

    for (auto time = 0.0; time < numCycles * signalCycleSeconds;
         time += TrafficSoak::stepSeconds)
    {
        soak.step(greeneStreet);
        crossings.note(soak);
    }

    eacp::LOG(soak.numLinesPassed,
              " lines passed, longest stand ",
              soak.longestStanding,
              " s");
    check(soak.longestStanding < 2.0 * signalCycleSeconds);
    check(crossings.crossed.size() == crossings.soho.entries.size());
    check(soak.numLinesPassed > numCycles * 1000);
    check(soak.overlapsInJunctions.empty());
    check(soak.overlapsOnRoads.empty());
    check(soak.passedOnRed.empty());
    check(soak.passedWithoutHold.empty());
    check(soak.newInJunction.empty());
    check(soak.jams.empty());
};
} // namespace SohoTrafficTests
