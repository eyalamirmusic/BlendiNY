#include "StruckCars.h"
#include "TrafficBodies.h"

#include <blendiny/Movement/CarContact.h>
#include <blendiny/Movement/PlanAxes.h>

#include <algorithm>
#include <cmath>

using namespace blendiny;
using Movement::Body;

namespace
{
// A lane that a car is pushed along takes no harder shove than this.
constexpr auto largestSpeedGain = 1.96;

void passSpeedOn(Traffic::Traffic& traffic, const Body& before, Body& after)
{
    auto axes = Movement::PlanAxes {after.pose.yaw};
    auto speedBefore = axes.alongOf(before.velocity);
    auto speed = std::clamp(
        axes.alongOf(after.velocity), 0.0, speedBefore + largestSpeedGain);

    after.velocity = {speed * axes.forward.x, speed * axes.forward.z};
    traffic.setSpeed(vehicleNumberOf(after), speed);
}

bool isMoved(const Body& before, const Body& after)
{
    return before.pose.x != after.pose.x || before.pose.z != after.pose.z;
}

Body* findBody(eacp::Vector<Body>& bodies, int id)
{
    auto found = std::ranges::find(bodies, id, &Body::id);
    return found != bodies.end() ? &*found : nullptr;
}
} // namespace

StruckCars::StruckCars(Movement::CollisionWorld& worldToUse)
    : world(worldToUse)
{
}

void StruckCars::advance(Traffic::Traffic& traffic,
                         eacp::Vector<Body>& bodies,
                         const Movement::Car* playerCar,
                         double seconds)
{
    if (struck.empty())
        return;

    steerToLanes(traffic);

    auto others = eacp::Vector<Body> {};

    for (auto& body: bodies)
        if (struck.find(body.id) == nullptr)
            others.add(body);

    auto othersBefore = others;
    auto player = std::optional<Body> {};

    if (playerCar != nullptr)
        player = Movement::bodyOf(*playerCar);

    struck.advance(world, others, player, seconds);

    for (auto index = 0; index < others.size(); ++index)
    {
        auto& before = othersBefore[index];
        auto& after = others[index];

        if (after.keepsLane && Movement::isKnockedAway(before, after))
        {
            passSpeedOn(traffic, before, after);
            *findBody(bodies, after.id) = after;
        }
    }

    placeIn(traffic);
    moveParkedCars();

    for (auto& body: bodies)
        if (auto* moved = struck.find(body.id))
            body = moved->body;

    struck.removeIf(
        [&](const Movement::StruckBody& car)
        { return car.isBackInLane && traffic.rejoin(vehicleNumberOf(car.body)); });
}

void StruckCars::strike(Traffic::Traffic& traffic,
                        eacp::Vector<Body>& bodies,
                        std::span<const Body> pushed)
{
    auto& parkedCars = world.getParkedBodies();

    for (auto after: pushed)
    {
        auto parked = after.isParked
                          ? parkedCars.find(after.id, {after.pose.x, after.pose.z})
                          : std::nullopt;
        auto* body = parked ? &*parked : findBody(bodies, after.id);

        if (body == nullptr)
            continue;

        auto isLoose = struck.find(after.id) != nullptr;

        auto isPushedAside = isMoved(*body, after);

        if (!isLoose && !isPushedAside && !Movement::isKnockedAway(*body, after))
            continue;

        if (after.keepsLane)
            passSpeedOn(traffic, *body, after);
        else
            struck.strike(after);

        *body = after;

        if (parked)
            parkedCars.move(after);
    }

    placeIn(traffic);
}

eacp::Vector<Body> StruckCars::standingCars() const
{
    auto standing = eacp::Vector<Body> {};

    for (auto& car: struck)
        if (car.isResting && !car.body.isParked)
            standing.add(car.body);

    return standing;
}

eacp::Vector<Body> StruckCars::stuckCars() const
{
    constexpr auto patienceSeconds = 20.0;
    auto stuck = eacp::Vector<Body> {};

    for (auto& car: struck)
        if (car.secondsStuck > patienceSeconds)
            stuck.add(car.body);

    return stuck;
}

void StruckCars::steerToLanes(const Traffic::Traffic& traffic)
{
    struck.removeIf(
        [&](Movement::StruckBody& car)
        {
            if (car.body.isParked)
                return false;

            auto* displaced = traffic.findDisplaced(vehicleNumberOf(car.body));

            if (displaced == nullptr)
                return true;

            auto& [position, direction] = displaced->lane;
            car.lane = Movement::LaneTarget {
                .pose = {.x = position.x,
                         .z = position.z,
                         .yaw = std::atan2(direction.x, -direction.z)},
                .wantedSpeed = displaced->wantedSpeed};
            return false;
        });
}

void StruckCars::placeIn(Traffic::Traffic& traffic) const
{
    for (auto& car: struck)
        if (!car.body.isParked)
            traffic.displace(vehicleNumberOf(car.body),
                             obstacleOf(car.body, world.getTerrain()));
}

// Those at rest are parked again, only somewhere else.
void StruckCars::moveParkedCars()
{
    for (auto& car: struck)
        if (car.body.isParked)
            world.getParkedBodies().move(car.body);

    struck.removeIf([](const Movement::StruckBody& car)
                    { return car.body.isParked && car.isResting; });
}
