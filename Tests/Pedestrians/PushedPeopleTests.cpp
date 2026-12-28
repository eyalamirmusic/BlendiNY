#include "CrowdScene.h"
#include "CrossingSoak.h"

#include <eacp/Core/Utils/Logging.h>

using namespace nano;
using namespace blendiny;
using namespace blendiny::Pedestrians;
using namespace PedestriansTests;

namespace PushedPeopleTests
{
using eacp::LOG;
using Movement::CollisionWorld;
using Movement::Walker;
using Movement::WalkerInput;

constexpr auto pi = std::numbers::pi;
constexpr auto mostPushed = 0.72;
constexpr auto rounding = 1e-6;

// A row of buildings north of z = 40, with a gap of 1.2 m that ends 3 m further in.
constexpr auto wallZ = 40.0;
constexpr auto gapX = 80.6;

eacp::Vector<World::Building> streetFront()
{
    return {FlatSidewalk::building(0.f, 0.f, 80.f, 40.f),
            FlatSidewalk::building(81.2f, 0.f, 160.f, 40.f),
            FlatSidewalk::building(79.f, 0.f, 82.f, 37.f)};
}

bool isTooNearAWall(const CollisionWorld& world, PlanVector place)
{
    constexpr auto tolerance = 0.003;
    return world.isInsideBuilding(place.rounded())
           || world.isNearBuilding(place, CollisionWorld::wallClearance - tolerance);
}

bool isAnyoneTooNearAWall(const CrowdScene& scene)
{
    return std::ranges::any_of(scene.shown,
                               [&](auto& person)
                               {
                                   return isTooNearAWall(
                                       scene.world,
                                       {person.position.x, person.position.z});
                               });
}

void addCrowd(CrowdScene& scene, PlanVector middle, int perSide, double spacing)
{
    for (auto row = 0; row < perSide; ++row)
        for (auto column = 0; column < perSide; ++column)
        {
            auto unevenness = 0.13 * std::sin(row * 7.0 + column * 3.0);
            auto fromMiddle = (perSide - 1) * 0.5;
            scene.add({middle.x + (column - fromMiddle) * spacing + unevenness,
                       middle.z + (row - fromMiddle) * spacing - unevenness},
                      row * 1.7 + column);
        }
}

auto tAlone = test("PushedPeople/changeNothingForAPlayerWhoIsNotNearAnyone") = []
{
    constexpr auto numFrames = 3600;
    auto world = FlatSidewalk::with(streetFront());

    auto inputOf = [](int frame)
    {
        return WalkerInput {.forward = std::sin(frame * 0.011) + 0.5,
                            .right = std::cos(frame * 0.017),
                            .run = frame % 900 > 450 ? 1.0 : 0.0,
                            .jump = frame % 400 == 0,
                            .yaw = frame * 0.004};
    };

    auto start = FlatSidewalk::at(80.0, 45.0);
    auto alone = Walker {world, start};
    auto path = eacp::Vector<PlanVector> {};

    for (auto frame = 0; frame < numFrames; ++frame)
    {
        alone.update(world, inputOf(frame), CrowdScene::frameSeconds);
        path.add(alone.getPosition());
    }

    auto scene = CrowdScene {world};

    for (auto x = 60.0; x < 100.0; x += 0.8)
        for (auto z = 41.0; z < 80.0; z += 0.8)
        {
            auto place = FlatSidewalk::at(x, z);
            auto isNearPath = [&](PlanVector point)
            { return metresBetween(point, place) < 0.7; };

            if (std::ranges::none_of(path, isNearPath))
                scene.add(place);
        }

    scene.putPlayerAt(start);
    auto numSame = 0;

    for (auto frame = 0; frame < numFrames; ++frame)
    {
        scene.player->update(
            scene.world, inputOf(frame), CrowdScene::frameSeconds, &scene.pushed);
        scene.update();

        auto position = scene.player->getPosition();
        numSame += position.x == path[frame].x && position.z == path[frame].z;
    }

    LOG(scene.unmoved.size(),
        " people beside a path of ",
        alone.getDistanceWalked(),
        " m");
    check(scene.unmoved.size() > 100);
    check(alone.getDistanceWalked() > 60.0);
    check(numSame == numFrames);
    check(scene.player->getDistanceWalked() == alone.getDistanceWalked());
    check(scene.player->getEyeHeight() == alone.getEyeHeight());
    check(scene.largestPush() == 0.0);
};

auto tCrowd = test("PushedPeople/letAPlayerSlideThroughACrowdAndNeverBack") = []
{
    constexpr auto numDirections = 24;
    constexpr auto secondsOfWalking = 8.0;

    for (auto isRunning: {false, true})
    {
        auto furthestBack = 0.0;
        auto furthestAside = 0.0;
        auto largestPush = 0.0;
        auto leastForward = 1000.0;
        auto nearest = 1000.0;

        for (auto index = 0; index < numDirections; ++index)
        {
            auto yaw = 2.0 * pi * index / numDirections;
            auto middle = FlatSidewalk::at(80.0, 80.0);
            auto direction = directionOf(yaw);
            auto start = PlanVector {middle.x - direction.x * 5.0,
                                     middle.z - direction.z * 5.0};

            auto scene = CrowdScene {FlatSidewalk::with({})};
            addCrowd(scene, middle, 7, 0.75);
            scene.putPlayerAt(start);
            auto forward = 0.0;

            for (auto frame = 0; frame < secondsOfWalking / CrowdScene::frameSeconds;
                 ++frame)
            {
                auto metres = scene.walk(yaw, isRunning);
                forward += metres;
                furthestBack = std::min(furthestBack, metres);
                largestPush = std::max(largestPush, scene.largestPush());
                nearest = std::min(nearest, scene.nearestToPlayer());
            }

            auto end = scene.player->getPosition();
            auto aside = std::abs((end.x - start.x) * direction.z
                                  - (end.z - start.z) * direction.x);
            furthestAside = std::max(furthestAside, aside);
            leastForward = std::min(leastForward, forward);

            scene.putPlayerAt(FlatSidewalk::at(10.0, 10.0));
            scene.rest(3.0);
            check(scene.largestPush() == 0.0);
        }

        LOG(isRunning ? "Running" : "Walking",
            " into a crowd: at least ",
            leastForward,
            " m forward, ",
            furthestBack,
            " m back, up to ",
            furthestAside,
            " m aside; people move up to ",
            largestPush,
            " m, the nearest is ",
            nearest,
            " m away");

        check(furthestBack >= -rounding);
        check(furthestAside > 0.1);
        check(leastForward > 9.0);
        check(largestPush > 0.2);
        check(largestPush <= mostPushed);
    }
};

auto tStanding = test("PushedPeople/goRoundAPlayerWhoStandsStill") = []
{
    constexpr auto pace = 1.4;
    auto scene = CrowdScene {FlatSidewalk::with({})};
    auto place = FlatSidewalk::at(80.0, 80.0);

    for (auto index = 0; index < 24; ++index)
    {
        auto heading = 2.0 * pi * index / 24;
        auto metres = 4.0 + index * 1.3;
        scene.add({place.x - std::sin(heading) * metres,
                   place.z - std::cos(heading) * metres},
                  heading,
                  pace);
    }

    scene.putPlayerAt(place);
    auto nearest = 1000.0;
    auto largestPush = 0.0;

    for (auto frame = 0; frame < 40.0 / CrowdScene::frameSeconds; ++frame)
    {
        scene.player->update(
            scene.world, {}, CrowdScene::frameSeconds, &scene.pushed);
        scene.update();
        nearest = std::min(nearest, scene.nearestToPlayer());
        largestPush = std::max(largestPush, scene.largestPush());
    }

    LOG("People walk past ", nearest, " m away, moved by up to ", largestPush, " m");
    check(scene.player->getPosition().x == place.x);
    check(scene.player->getPosition().z == place.z);
    check(nearest > 0.3);
    check(largestPush <= mostPushed);
    check(scene.largestPush() == 0.0);
};

auto tWall = test("PushedPeople/neverGoThroughAWallNorDoesThePlayer") = []
{
    auto numTooNear = 0;
    auto numPeopleTooNear = 0;
    auto furthestBack = 0.0;
    auto largestPush = 0.0;

    // From the middle of a crowd along the wall, against it and along it.
    for (auto isRunning: {false, true})
        for (auto yaw = -0.5 * pi; yaw < 0.51 * pi; yaw += pi / 12.0)
        {
            auto scene = CrowdScene {FlatSidewalk::with(streetFront())};
            addCrowd(scene, FlatSidewalk::at(60.0, wallZ + 2.2), 6, 0.7);
            scene.putPlayerAt(FlatSidewalk::at(60.0, wallZ + 2.5));

            for (auto frame = 0; frame < 5.0 / CrowdScene::frameSeconds; ++frame)
            {
                auto metres = scene.walk(yaw, isRunning);
                furthestBack = std::min(furthestBack, metres);
                largestPush = std::max(largestPush, scene.largestPush());
                numTooNear +=
                    isTooNearAWall(scene.world, scene.player->getPosition());
                numPeopleTooNear += isAnyoneTooNearAWall(scene);
            }
        }

    LOG("Against a wall: ",
        numTooNear,
        " frames of the player and ",
        numPeopleTooNear,
        " of people in it, ",
        furthestBack,
        " m back");
    check(numTooNear == 0);
    check(numPeopleTooNear == 0);
    check(furthestBack >= -rounding);
    check(largestPush <= mostPushed);
};

// Returns the seconds until the player has got that far, or nothing.
std::optional<double>
    secondsToLeave(CrowdScene& scene, double yaw, double metres, bool isRunning)
{
    constexpr auto longest = 8.0;
    auto start = scene.player->getPosition();

    for (auto seconds = 0.0; seconds < longest; seconds += CrowdScene::frameSeconds)
    {
        scene.walk(yaw, isRunning);

        if (isTooNearAWall(scene.world, scene.player->getPosition())
            || isAnyoneTooNearAWall(scene))
            return {};

        if (metresForward(start, scene.player->getPosition(), yaw) >= metres)
            return seconds;
    }

    return {};
}

auto tTrapped = test("PushedPeople/cannotLockThePlayerInAgainstAWall") = []
{
    auto longest = 0.0;
    auto numTrapped = 0;

    // Two rows shoulder to shoulder around a player whose back is at the wall.
    for (auto isRunning: {false, true})
        for (auto yaw = 0.6 * pi; yaw < 1.41 * pi; yaw += pi / 20.0)
        {
            auto scene = CrowdScene {FlatSidewalk::with(streetFront())};
            auto place = FlatSidewalk::at(60.0, wallZ + 0.24);

            for (auto radius: {0.46, 0.88})
            {
                auto numPeople = (int) (pi * radius / 0.4);

                for (auto index = 0; index <= numPeople; ++index)
                {
                    auto angle = pi * index / numPeople;
                    scene.add(
                        {place.x + std::cos(angle) * radius,
                         std::max(place.z, place.z + std::sin(angle) * radius)});
                }
            }

            scene.putPlayerAt(place);
            scene.rest(1.0);
            auto seconds = secondsToLeave(scene, yaw, 2.5, isRunning);
            numTrapped += !seconds;
            longest = std::max(longest, seconds.value_or(0.0));
        }

    LOG("The player gets out within ",
        longest,
        " s, trapped ",
        numTrapped,
        " times");
    check(numTrapped == 0);

    // At the end of a gap that two people fill, who have no room to give way.
    for (auto isRunning: {false, true})
    {
        auto scene = CrowdScene {FlatSidewalk::with(streetFront())};
        scene.add(FlatSidewalk::at(gapX - 0.33, wallZ - 1.0), 0.5 * pi);
        scene.add(FlatSidewalk::at(gapX + 0.33, wallZ - 1.0), 0.5 * pi);
        scene.putPlayerAt(FlatSidewalk::at(gapX, wallZ - 2.5));

        auto seconds = secondsToLeave(scene, pi, 4.0, isRunning);
        LOG("Out of the gap in ", seconds.value_or(-1.0), " s");
        check(seconds.has_value());
    }
};

// Someone who runs into the people at a crosswalk, one after the other.
struct Troublemaker
{
    explicit Troublemaker(PlanVector start)
        : walker(worldWithPosts(), start)
    {
    }

    void step(const CrossingWalkers& people, double seconds)
    {
        auto target = targetIn(people);

        if (!target)
            return;

        // From another side every time.
        if (metresBetween(*target, walker.getPosition()) > 4.0
            || numSteps++ % 90 == 0)
        {
            angle += 2.4;
            auto place = PlanVector {target->x + std::sin(angle),
                                     target->z + std::cos(angle)};
            auto feet = worldWithPosts().floorHeight(target->rounded());

            if (worldWithPosts().canStand(place.rounded(), feet))
                walker = Walker {worldWithPosts(), place};
        }

        walker.update(worldWithPosts(),
                      {.forward = 1.0,
                       .run = numSteps % 180 < 90 ? 0.0 : 1.0,
                       .yaw = yawTowards(walker.getPosition(), *target)},
                      seconds,
                      &pushed);
    }

    // Whoever is on the road, or else waits.
    std::optional<PlanVector> targetIn(const CrossingWalkers& people) const
    {
        auto target = std::optional<PlanVector> {};
        auto nearest = 1000.0;

        people.forEachWalker(
            [&](const CrossingWalker& person, const CrossingPath& path)
            {
                auto metres =
                    metresBetween(person.now.position, walker.getPosition());
                auto isOnRoad = person.now.distance > path.waitingPoint
                                && person.now.distance < path.farWaitingPoint;
                metres += isOnRoad ? 0.0 : 200.0;

                if (person.now.distance < path.farWaitingPoint && metres < nearest)
                {
                    nearest = metres;
                    target = person.now.position;
                }
            });

        return target;
    }

    Walker walker;
    PushedPeople pushed {worldWithPosts()};
    double angle = 0.0;
    int numSteps = 0;
};

auto tCars = test("PushedPeople/areNeverPushedInFrontOfACar") = []
{
    constexpr auto asphalt = (int) World::Surface::Asphalt;

    for (auto corner:
         {World::PointXZ {-2374.f, -12931.f}, World::PointXZ {-1684.f, -10718.f}})
    {
        auto soak = CrossingSoak {Yielding::On};
        auto trouble = Troublemaker {{corner.x, corner.z}};
        auto numPushedOnRoad = 0;
        auto numPushedAtKerb = 0;
        auto numTouched = 0;
        auto numOnUnkeptRoad = 0;
        auto largestPush = 0.0;
        auto largestJump = 0.0;
        auto pushes = std::map<std::uint32_t, PlanVector> {};

        auto step = [&](bool hasPlayer)
        {
            soak.step(corner);
            auto& people = soak.people.people;
            auto seconds = (soak.people.numSteps + 0.5) * CrossingSoak::stepSeconds;

            if (hasPlayer)
                trouble.step(people, CrossingSoak::stepSeconds);

            auto unmoved = people.getAppearances();
            auto shown = unmoved;
            auto player = std::optional<World::PointXZ> {};

            if (hasPlayer)
                player = trouble.walker.getPosition().rounded();

            trouble.pushed.update(shown, player, seconds, &people);
            auto pushesBefore = std::exchange(pushes, {});
            auto numPushed = 0;

            for (auto index = 0; index < shown.size(); ++index)
            {
                auto& person = shown[index];
                auto& start = unmoved[index].position;
                auto push = PlanVector {(double) person.position.x - start.x,
                                        (double) person.position.z - start.z};
                auto metres = metresBetween({}, push);
                pushes[person.id] = push;

                if (auto before = pushesBefore.find(person.id);
                    before != pushesBefore.end())
                    largestJump =
                        std::max(largestJump, metresBetween(before->second, push));

                if (metres == 0.0)
                    continue;

                ++numPushed;
                largestPush = std::max(largestPush, metres);

                auto isOnRoad = surfaceUnder(person.position) == asphalt;
                numPushedOnRoad += isOnRoad;
                numPushedAtKerb += !isOnRoad;

                if (!isOnRoad)
                    continue;

                numOnUnkeptRoad += !people.stripKeptClearFor(person.id);

                auto moved = CrossingWalker {};
                moved.now.position = {person.position.x, person.position.z};

                for (auto& car: soak.cars.traffic.getAppearances())
                    numTouched += touches(car, moved);
            }

            return numPushed;
        };

        for (auto left = std::lround(3.0 * Traffic::signalCycleSeconds
                                     / CrossingSoak::stepSeconds);
             left > 0;
             --left)
            step(true);

        auto numStillPushed = 0;

        for (auto left = 90; left > 0; --left)
            numStillPushed = step(false);

        LOG("Pushed on the road ",
            numPushedOnRoad,
            " times and beside it ",
            numPushedAtKerb,
            ", by up to ",
            largestPush,
            " m and ",
            largestJump,
            " m in a step; ",
            numTouched,
            " times touched by a car, ",
            numOnUnkeptRoad,
            " times where cars do not stop");

        check(numPushedOnRoad > 100);
        check(numPushedAtKerb > 100);
        check(numTouched == 0);
        check(numOnUnkeptRoad == 0);
        check(largestPush <= mostPushed);
        check(numStillPushed == 0);
        check(!soak.yielded.empty());
    }
};
} // namespace PushedPeopleTests
