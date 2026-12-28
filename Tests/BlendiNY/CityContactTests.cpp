#include "Common.h"

#include "../Pedestrians/CrowdScene.h"

#include <blendiny/Movement/StandingPlace.h>
#include <blendiny/Pedestrians/StepsAside.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <map>

using namespace nano;

namespace CityContactTests
{
using namespace blendiny;
using namespace blendiny::Pedestrians;
using eacp::LOG;
using Movement::PlanVector;
using PedestriansTests::metresBetween;
using PedestriansTests::metresForward;
using PedestriansTests::yawTowards;
using World::PointXZ;

constexpr auto frameSeconds = 1.0 / 60.0;

PlanVector exact(PointXZ point)
{
    return {point.x, point.z};
}

struct Contacts
{
    int numPushed = 0;
    int numOffSidewalk = 0;
    int numInBuildings = 0;
    int numPlayerInBuildings = 0;
    int numPlayerNowhere = 0;
    double furthestBack = 0.0;
    double largestPush = 0.0;
    double largestJump = 0.0;

    // How long the player got nowhere.
    double longestStop = 0.0;
};

std::optional<int> surfaceOf(PointXZ point)
{
    auto ground = city()->getWorld().getGround().levelAt(point);
    return ground ? std::optional {ground->surface} : std::nullopt;
}

// A player who walks and runs into whoever is nearest, for two minutes.
Contacts bumpInto(PointXZ start)
{
    constexpr auto secondsWatched = 120.0;
    constexpr auto secondsPerTarget = 3.0;
    constexpr auto radius = 44.0;

    auto& world = city()->getWorld();
    auto& routes = city()->getSidewalks();
    auto stepsAside = StepsAside {routes, world};
    auto pushed = PushedPeople {world};
    auto place = Movement::findStandingPlace(world, start)->position;
    auto player = Movement::Walker {world, exact(place)};
    auto target = std::optional<std::uint32_t> {};
    auto pushes = std::map<std::uint32_t, PlanVector> {};
    auto people = eacp::Vector<PedestrianAppearance> {};
    auto found = Contacts {};
    auto stopped = 0.0;

    for (auto frame = 0; frame < (int) (secondsWatched / frameSeconds); ++frame)
    {
        auto seconds = frame * frameSeconds;
        auto position = player.getPosition();

        auto metresTo = [&](const PedestrianAppearance& person)
        { return metresBetween(exact(person.position), position); };

        if (frame % (int) (secondsPerTarget / frameSeconds) == 0 && !people.empty())
        {
            // Not the same one again.
            auto known = target;
            target =
                std::ranges::min_element(
                    people,
                    {},
                    [&](auto& person)
                    {
                        return metresTo(person) + (person.id == known ? 100.0 : 0.0);
                    })
                    ->id;
        }

        auto seen =
            std::ranges::find(people, target.value_or(0), &PedestrianAppearance::id);

        if (target && seen != people.end())
        {
            auto yaw = yawTowards(position, exact(seen->position));
            auto isRunning = frame / 600 % 2 == 1;
            player.update(world,
                          {.forward = 1.0, .run = isRunning ? 1.0 : 0.0, .yaw = yaw},
                          frameSeconds,
                          &pushed);

            auto metres = metresForward(position, player.getPosition(), yaw);
            found.furthestBack = std::min(found.furthestBack, metres);
            auto isStopped =
                metresBetween(position, player.getPosition()) < 0.1 * frameSeconds;
            stopped = isStopped ? stopped + frameSeconds : 0.0;
            found.longestStop = std::max(found.longestStop, stopped);
        }

        auto now = player.getPosition();
        found.numPlayerInBuildings += world.isInsideBuilding(now.rounded());
        found.numPlayerNowhere +=
            !world.canStand(now.rounded(), (float) player.getFloorHeight());

        stepsAside.update({now.rounded(), true}, seconds);
        people.clear();

        for (auto& onLine: routes.walkersNear(now.rounded(), radius, seconds))
        {
            auto walker = stepsAside.apply(onLine);
            people.add(routes.appearanceOf(walker,
                                           world.floorHeight(walker.pose.position)));
        }

        auto unmoved = people;
        pushed.update(people, now.rounded(), seconds);
        auto pushesBefore = std::exchange(pushes, {});

        for (auto index = 0; index < people.size(); ++index)
        {
            auto& person = people[index];
            auto from = unmoved[index].position;
            auto push = PlanVector {(double) person.position.x - from.x,
                                    (double) person.position.z - from.z};
            auto metres = metresBetween({}, push);
            pushes[person.id] = push;

            if (auto before = pushesBefore.find(person.id);
                before != pushesBefore.end())
                found.largestJump =
                    std::max(found.largestJump, metresBetween(before->second, push));

            if (metres == 0.0)
                continue;

            ++found.numPushed;
            found.largestPush = std::max(found.largestPush, metres);
            found.numOffSidewalk += surfaceOf(person.position) != surfaceOf(from);
            found.numInBuildings += world.isInsideBuilding(person.position)
                                    && !world.isInsideBuilding(from);
        }
    }

    return found;
}

void checkContacts(const char* name, PointXZ place)
{
    auto found = bumpInto(place);

    LOG(name,
        ": pushed ",
        found.numPushed,
        " times, by up to ",
        found.largestPush,
        " m and ",
        found.largestJump,
        " m in a frame; off the sidewalk ",
        found.numOffSidewalk,
        ", in buildings ",
        found.numInBuildings,
        ", the player in one ",
        found.numPlayerInBuildings,
        ", back by ",
        found.furthestBack,
        " m, and stopped for ",
        found.longestStop,
        " s");

    check(found.numPushed > 100);
    check(found.largestPush <= 0.72);
    check(found.numOffSidewalk == 0);
    check(found.numInBuildings == 0);
    check(found.numPlayerInBuildings == 0);
    check(found.numPlayerNowhere == 0);
    check(found.longestStop < 2.0);
}

auto tMidtown = test("CityContact/keepsMidtownsPeopleOnTheirSidewalks") = []
{ checkContacts("Midtown", {-700.f, -3900.f}); };

auto tTimesSquare = test("CityContact/keepsTimesSquaresPeopleOnTheirSidewalks") = []
{ checkContacts("Times Square", {-983.f, -3974.f}); };

auto tSoho = test("CityContact/keepsSohosPeopleOnTheirSidewalks") = []
{ checkContacts("SoHo", {-0.15f, -73.2f}); };
} // namespace CityContactTests
