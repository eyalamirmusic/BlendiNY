#include <blendiny/Movement/StandingPlace.h>
#include <blendiny/View/Player.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <utility>

using namespace nano;

namespace PlayerTests
{
using namespace blendiny;
using Movement::CollisionWorld;
using Movement::standingPlaceReach;
using View::FlyingCamera;
using View::Player;
using View::PlayerInput;
using View::Vec3;
using World::PointXZ;

constexpr auto frameSeconds = 1.f / 60.f;
constexpr auto millimetre = 0.001f;
constexpr auto eyeAboveFeet = (float) Movement::Walker::eyeAboveFeet;

constexpr auto greeneStreet = Vec3 {-0.15f, 7.91f, -73.2f};
constexpr auto greeneStreetRoadHeight = 6.255f;
constexpr auto middleOfTheHudson = Vec3 {-2750.f, 50.f, -3000.f};

struct City
{
    eacp::Vector<World::Tile> tiles = World::TileArchive::embedded().loadAll();
    std::shared_ptr<const CollisionWorld> world =
        std::make_shared<const CollisionWorld>(
            CollisionWorld::ofCity(tiles, World::CityPlan::embedded()));
};

const City& city()
{
    static const auto shared = City {};
    return shared;
}

FlyingCamera cameraAt(const Vec3& position)
{
    auto camera = FlyingCamera {};
    camera.setPosition(position);
    camera.setDirection(0.f, 0.f);
    return camera;
}

Player flyingAt(const Vec3& position)
{
    auto player = Player {cameraAt(position)};
    player.setWorld(city().world);
    return player;
}

Player walkingAt(const Vec3& position)
{
    auto player = flyingAt(position);
    player.walk();
    return player;
}

void updateFor(Player& player, PlayerInput input, float seconds)
{
    input.seconds = frameSeconds;

    for (auto frame = 0; frame < std::lround(seconds / frameSeconds); ++frame)
        player.update(input);
}

PointXZ planPosition(const Player& player)
{
    auto& eye = player.getCamera().getPosition();
    return {eye.x, eye.z};
}

float distanceBetween(PointXZ a, PointXZ b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

bool isNear(float a, float b)
{
    return std::abs(a - b) < millimetre;
}

bool eyeStandsOnTheFloor(const Player& player)
{
    auto position = planPosition(player);
    auto floor = city().world->floorHeight(position);

    return city().world->canStand(position, floor)
           && isNear(player.getCamera().getPosition().y, floor + eyeAboveFeet);
}

auto tStart = test("Player/startsOnFootOnGreeneStreet") = []
{
    auto player = walkingAt(greeneStreet);
    auto& eye = player.getCamera().getPosition();

    check(player.isWalking());
    check(isNear(eye.x, greeneStreet.x));
    check(isNear(eye.y, greeneStreetRoadHeight + eyeAboveFeet));
    check(isNear(eye.z, greeneStreet.z));
};

auto tWaits = test("Player/hoversUntilThereIsAWorldToLandIn") = []
{
    auto player = Player {cameraAt(greeneStreet)};
    player.walk();
    updateFor(player, {.move = {0.f, 0.f, 1.f}, .look = {1.f, 0.f}}, 0.5f);

    check(!player.isWalking());
    check(isNear(player.getCamera().getPosition().z, greeneStreet.z));
    check(player.getCamera().getYaw() > 0.f);

    player.setWorld(city().world);
    check(player.isWalking());
};

auto tStopsWaiting = test("Player/canFlyOnInsteadOfWaitingForAWorld") = []
{
    auto player = Player {cameraAt(greeneStreet)};
    player.walk();
    player.update({.switchMode = true});
    player.setWorld(city().world);
    updateFor(player, {.move = {0.f, 0.f, 1.f}}, 0.5f);

    check(!player.isWalking());
    check(player.getCamera().getPosition().z < greeneStreet.z - 5.f);
};

auto tStaysFlying = test("Player/aWorldAloneDoesNotEndFlying") = []
{ check(!flyingAt(greeneStreet).isWalking()); };

auto tLands = test("Player/landingLooksLevelTheSameWayAtTheUsualZoom") = []
{
    using eacp::Maths::radians;
    constexpr auto yaw = 0.7f;
    constexpr auto pitch = -0.3f;

    auto camera = cameraAt({0.f, 80.f, -73.2f});
    camera.setDirection(yaw, pitch);
    camera.setVerticalFov(radians(40.f));
    auto player = Player {camera};
    player.setWorld(city().world);

    player.update({.switchMode = true, .seconds = frameSeconds});
    check(player.isWalking());
    check(eyeStandsOnTheFloor(player));
    check(isNear(player.getCamera().getYaw(), yaw));
    check(isNear(player.getCamera().getPitch(), 0.093f));
    check(isNear(player.getCamera().getVerticalFov(), radians(67.f)));
};

auto tKeepsView = test("Player/startingOnFootKeepsTheView") = []
{
    auto camera = cameraAt(greeneStreet);
    camera.setDirection(0.172f, 0.242f);
    camera.setVerticalFov(1.2f);
    auto player = Player {camera};
    player.walk();
    player.setWorld(city().world);

    check(player.isWalking());
    check(isNear(player.getCamera().getPitch(), 0.242f));
    check(isNear(player.getCamera().getVerticalFov(), 1.2f));
};

auto tTakesOff = test("Player/takesOffToAViewOverTheCity") = []
{
    auto player = walkingAt(greeneStreet);
    player.update({.switchMode = true, .seconds = frameSeconds});
    check(!player.isWalking());

    updateFor(player, {}, 1.f);
    auto ground =
        city().world->getTerrain().heightAt({greeneStreet.x, greeneStreet.z});
    check(isNear(player.getCamera().getPosition().y, ground + 112.f));
    check(isNear(player.getCamera().getPosition().x, greeneStreet.x));
    check(isNear(player.getCamera().getPitch(), -0.46f));
};

auto tTakeOffFloor = test("Player/takesOffFromTheGroundEvenInAJump") = []
{
    auto player = walkingAt(greeneStreet);
    auto standing = player.getCamera().getPosition().y;
    player.update({.jump = true, .seconds = frameSeconds});
    updateFor(player, {}, 0.3f);
    check(player.getCamera().getPosition().y > standing + 0.6f);

    player.update({.switchMode = true});
    auto ground =
        city().world->getTerrain().heightAt({greeneStreet.x, greeneStreet.z});
    check(isNear(player.getCamera().getPosition().y, ground + eyeAboveFeet));
};

auto tLookInClimb = test("Player/lookingAroundInATakeOffKeepsThePitch") = []
{
    auto player = walkingAt(greeneStreet);
    player.update({.switchMode = true});
    player.update({.look = {1.f, 0.f}});
    updateFor(player, {}, 1.f);

    check(isNear(player.getCamera().getPitch(), 0.f));
    check(player.getCamera().getPosition().y > 100.f);
};

auto tHeldJump = test("Player/aKeyHeldForClimbingDoesNotJumpOnLanding") = []
{
    auto player = flyingAt({0.f, 80.f, -73.2f});
    player.update({.jump = true, .switchMode = true, .seconds = frameSeconds});
    updateFor(player, {.jump = true}, 0.3f);
    check(player.isWalking());
    check(eyeStandsOnTheFloor(player));
};

auto tFlyFrom = test("Player/canWalkAgainAfterFlyingFromElsewhere") = []
{
    auto player = walkingAt(greeneStreet);
    player.flyFrom(cameraAt({0.f, 80.f, -100.f}));

    check(!player.isWalking());
    check(isNear(player.getCamera().getPosition().y, 80.f));

    player.walk();
    check(player.isWalking());
    check(eyeStandsOnTheFloor(player));
};

auto tRoof = test("Player/landsBesideABuildingFromAboveItsRoof") = []
{
    constexpr auto flightHeight = 400.f;
    auto numLandings = 0;

    for (auto& tile: city().tiles)
    {
        if (tile.key.j != -30 || tile.buildings.empty())
            continue;

        auto footprint = Movement::Footprint {tile.buildings[0]};
        auto& [lowest, highest] = footprint.bounds;
        auto middle =
            PointXZ {(lowest.x + highest.x) / 2.f, (lowest.z + highest.z) / 2.f};

        if (!footprint.contains(middle))
            continue;

        auto player = flyingAt({middle.x, flightHeight, middle.z});
        player.update({.switchMode = true, .seconds = frameSeconds});

        check(player.isWalking());
        check(eyeStandsOnTheFloor(player));
        check(!footprint.contains(planPosition(player)));
        check(distanceBetween(planPosition(player), middle) < standingPlaceReach);
        ++numLandings;
    }

    check(numLandings > 5);
};

auto tRiver = test("Player/fliesOnOverTheRiver") = []
{
    auto player = flyingAt(middleOfTheHudson);
    player.update({.switchMode = true, .seconds = frameSeconds});

    check(!player.isWalking());
    check(isNear(player.getCamera().getPosition().y, middleOfTheHudson.y));

    updateFor(player, {.move = {0.f, 0.f, 1.f}}, 1.f);
    check(player.getCamera().getPosition().z < middleOfTheHudson.z - 10.f);
};

auto tSpeeds = test("Player/walksRunsAndMovesSideways") = []
{
    auto distanceAfterASecond = [](const PlayerInput& input)
    {
        auto player = walkingAt(greeneStreet);
        updateFor(player, input, 1.f);
        return PointXZ {planPosition(player).x - greeneStreet.x,
                        planPosition(player).z - greeneStreet.z};
    };

    auto walked = distanceAfterASecond({.move = {0.f, 0.f, 1.f}});
    auto ran = distanceAfterASecond({.move = {0.f, 0.f, 1.f}, .fast = true});
    auto sidestepped = distanceAfterASecond({.move = {1.f, 0.f, 0.f}});

    check(std::abs(walked.z + 2.25f) < 0.01f);
    check(std::abs(ran.z + 5.9f) < 0.01f);
    check(std::abs(sidestepped.x - 2.25f) < 0.01f);
};

auto tJump = test("Player/jumpsOnFoot") = []
{
    auto player = walkingAt(greeneStreet);
    auto standing = player.getCamera().getPosition().y;
    player.update({.jump = true, .seconds = frameSeconds});
    updateFor(player, {}, 0.3f);

    check(player.getCamera().getPosition().y > standing + 0.6f);

    updateFor(player, {}, 1.f);
    check(isNear(player.getCamera().getPosition().y, standing));
};

auto tTurns = test("Player/turnsAtASteadyRate") = []
{
    auto player = walkingAt(greeneStreet);
    updateFor(player, {.turn = 1.f}, 0.5f);
    check(std::abs(player.getCamera().getYaw() - 0.79f) < 0.01f);
};

auto tZooms = test("Player/theWheelZoomsOnFootAndInFlight") = []
{
    using eacp::Maths::radians;
    constexpr auto notchUp = PlayerInput {.zoomWheelPixels = -100.f};

    auto player = walkingAt(greeneStreet);
    auto fov = [&] { return player.getCamera().getVerticalFov(); };
    auto startFov = fov();

    player.update(notchUp);
    check(isNear(fov(), startFov - radians(3.2f)));

    player.update({.switchMode = true});
    check(isNear(fov(), radians(69.f)));

    player.update(notchUp);
    check(isNear(fov(), radians(65.8f)));
};

auto tWheelSpeed = test("Player/theWheelDoesNotChangeTheFlyingSpeed") = []
{
    auto flownAfterZooming = [](float wheelPixels)
    {
        auto player = flyingAt({0.f, 80.f, -73.2f});
        player.update({.zoomWheelPixels = wheelPixels});
        updateFor(player, {.move = {0.f, 0.f, 1.f}}, 0.5f);
        return player.getCamera().getPosition().z;
    };

    check(flownAfterZooming(0.f) == flownAfterZooming(-500.f));
};

auto tLongFrame = test("Player/aLongFrameDoesNotCarryItFar") = []
{
    constexpr auto aMinute = PlayerInput {
        .move = {0.f, 0.f, 1.f}, .turn = 1.f, .fast = true, .seconds = 60.f};
    constexpr auto runInLongestFrame =
        (float) Movement::Walker::runSpeed * Player::longestFrame;

    auto walking = walkingAt(greeneStreet);
    walking.update(aMinute);

    auto start = PointXZ {greeneStreet.x, greeneStreet.z};
    auto distance = distanceBetween(planPosition(walking), start);
    check(distance > 0.f && distance < runInLongestFrame + millimetre);
    check(walking.getCamera().getYaw() < 0.2f);

    auto flying = flyingAt(greeneStreet);
    constexpr auto fastestFlight = 239.f;
    flying.update(aMinute);
    check(distanceBetween(planPosition(flying), start)
          < fastestFlight * Player::longestFrame);
};

auto tLongJump = test("Player/aLongFrameDoesNotDropAJumpThroughTheGround") = []
{
    auto player = walkingAt(greeneStreet);
    auto standing = player.getCamera().getPosition().y;
    auto deepestLandingDip = 0.05f;
    player.update({.jump = true, .seconds = frameSeconds});

    for (auto frame = 0; frame < 20; ++frame)
    {
        player.update({.seconds = 5.f});
        check(player.getCamera().getPosition().y > standing - deepestLandingDip);
    }

    check(isNear(player.getCamera().getPosition().y, standing));
};

using StreetPoint = std::pair<float, float>;

StreetPoint streetPoint(PointXZ point)
{
    return {point.x, point.z};
}

PointXZ planPoint(StreetPoint point)
{
    return {point.first, point.second};
}

// Neighbouring segments share their end points exactly.
class StreetMap
{
public:
    explicit StreetMap(const eacp::Vector<World::Tile>& tiles)
    {
        for (auto& tile: tiles)
            for (auto& segment: tile.streets)
                if (segment.roadClass == World::RoadClass::Street)
                {
                    auto start = streetPoint(segment.start);
                    auto end = streetPoint(segment.end);
                    neighbours[start].add(end);
                    neighbours[end].add(start);
                }
    }

    eacp::Vector<PointXZ> route(PointXZ from, PointXZ to) const
    {
        auto start = nearest(from);
        auto goal = nearest(to);
        auto distances = std::map<StreetPoint, float> {{start, 0.f}};
        auto previous = std::map<StreetPoint, StreetPoint> {};
        auto open = std::set<std::pair<float, StreetPoint>> {{0.f, start}};

        while (!open.empty())
        {
            auto [distance, point] = *open.begin();
            open.erase(open.begin());

            for (auto& next: neighbours.at(point))
            {
                auto length = distanceBetween(planPoint(point), planPoint(next));
                auto candidate = distance + length;
                auto known = distances.find(next);

                if (known != distances.end())
                {
                    if (known->second <= candidate)
                        continue;

                    open.erase({known->second, next});
                }

                distances[next] = candidate;
                previous[next] = point;
                open.insert({candidate, next});
            }
        }

        auto result = eacp::Vector<PointXZ> {planPoint(goal)};

        for (auto step = previous.find(goal); step != previous.end();
             step = previous.find(step->second))
            result.add(planPoint(step->second));

        std::ranges::reverse(result);
        return result;
    }

private:
    StreetPoint nearest(PointXZ wanted) const
    {
        auto best = StreetPoint {};
        auto bestDistance = std::numeric_limits<float>::infinity();

        for (auto& [point, others]: neighbours)
            if (auto distance = distanceBetween(planPoint(point), wanted);
                distance < bestDistance)
            {
                best = point;
                bestDistance = distance;
            }

        return best;
    }

    std::map<StreetPoint, eacp::Vector<StreetPoint>> neighbours;
};

// As a mouse would turn it, with no other access to the player.
float lookTowards(const Player& player, PointXZ target)
{
    auto position = planPosition(player);
    auto wanted = std::atan2(target.x - position.x, position.z - target.z);
    auto turn =
        std::remainder(wanted - player.getCamera().getYaw(), eacp::Maths::twoPi);

    return turn / player.getCamera().getRadiansPerLookCount();
}

bool runTo(Player& player, PointXZ target)
{
    constexpr auto closeEnough = 0.3f;
    constexpr auto runSpeed = (float) Movement::Walker::runSpeed;
    constexpr auto allowedDelay = 1.f;

    auto distance = distanceBetween(planPosition(player), target);
    auto allowedSeconds = distance / runSpeed + allowedDelay;

    for (auto seconds = 0.f; seconds < allowedSeconds; seconds += frameSeconds)
    {
        if (distanceBetween(planPosition(player), target) < closeEnough)
            return true;

        player.update({.move = {0.f, 0.f, 1.f},
                       .look = {lookTowards(player, target), 0.f},
                       .fast = true,
                       .seconds = frameSeconds});
    }

    return false;
}

auto tWalk = test("Player/runsFromSohoToCentralParkAlongTheStreets") = []
{
    constexpr auto centerDriveInThePark = PointXZ {-797.8f, -5187.8f};

    auto route = StreetMap {city().tiles}.route({greeneStreet.x, greeneStreet.z},
                                                centerDriveInThePark);
    auto player = walkingAt(greeneStreet);
    auto numDelayed = 0;
    auto length = 0.f;
    auto previous = planPosition(player);

    for (auto point: route)
    {
        length += distanceBetween(previous, point);
        previous = point;
        numDelayed += runTo(player, point) ? 0 : 1;
    }

    check(route.size() > 50);
    check(length > 5000.f && length < 6000.f);
    check(numDelayed == 0);
    check(player.isWalking());
    check(distanceBetween(planPosition(player), centerDriveInThePark) < 1.f);
};
} // namespace PlayerTests
