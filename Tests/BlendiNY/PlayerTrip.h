#pragma once

#include "Common.h"

#include <CityTraffic.h>

#include <blendiny/Movement/CarContact.h>
#include <blendiny/Movement/PlanAxes.h>
#include <blendiny/View/Driver.h>

#include <eacp/Core/Utils/Time.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace PlayerInTrafficTests
{
using namespace blendiny;
using Movement::Body;
using View::DriverControls;
using World::PointXZ;

constexpr auto frameSeconds = 1.0 / 60.0;
constexpr auto seatKey = DriverControls {.getInOrOut = true};

// Plays frames the way the app does.
struct Trip
{
    Trip(std::shared_ptr<const LoadedCity> cityToUse, PointXZ start, float yaw = 0.f)
        : place(std::move(cityToUse))
    {
        auto streets = std::shared_ptr<const Movement::PickupStreets> {
            place, &place->getPickupStreets()};

        traffic.start(place);
        player.setWorld(traffic.getWorld());
        driver.setWorld(traffic.getWorld(), streets);
        land(start, yaw);
    }

    void land(PointXZ point, float yaw)
    {
        auto camera = View::FlyingCamera {};
        auto ground = place->getWorld().getTerrain().heightAt(point);
        camera.setPosition({point.x, ground + 50.f, point.z});
        camera.setDirection(yaw, 0.f);
        player.flyFrom(camera);
        player.walk();
    }

    Traffic::Viewer viewer() const
    {
        auto eye = driver.getPose(player).position;

        return {.position = {eye.x, eye.z},
                .eyeHeight = eye.y,
                .isOnFoot = !driver.isDriving() && player.isWalking()};
    }

    void frame(DriverControls controls = {}, double seconds = frameSeconds)
    {
        controls.seconds = seconds;
        auto stopwatch = eacp::Time::Stopwatch {};
        traffic.update(viewer(), seconds, driver.getCar());
        trafficMilliseconds = stopwatch.elapsedMilliseconds();
        driver.update(player, controls, traffic.getBodies());
        traffic.strike(driver.getPushedBodies());

        if (!driver.isDriving())
            player.update({.seconds = (float) seconds});

        deepestOverlap = std::max(deepestOverlap, overlap());
    }

    void run(double seconds, const DriverControls& controls = {})
    {
        for (auto count = std::lround(seconds / frameSeconds); count > 0; --count)
            frame(controls);
    }

    // Stops as soon as the player's car is gone and every struck car is back in its
    // lane, because nothing can be struck after that. Returns the seconds it took.
    double runUntilNoneIsStruck(double mostSeconds)
    {
        auto isDone = [&]
        { return driver.getCar() == nullptr && traffic.struckCarCount() == 0; };

        auto mostFrames = std::lround(mostSeconds / frameSeconds);
        auto count = 0L;

        do
        {
            frame();
            ++count;
        } while (count < mostFrames && !isDone());

        return (double) count * frameSeconds;
    }

    double overlap() const
    {
        auto deepest = 0.0;

        if (auto* car = driver.getCar())
        {
            auto others = parkedBodies().near({car->x, car->z}, 6.0);
            others.addFrom(traffic.getBodies());

            for (auto& other: others)
                if (auto contact =
                        Movement::contactBetween(Movement::bodyOf(*car), other))
                    deepest = std::max(deepest, contact->depth);
        }

        return deepest;
    }

    const Movement::ParkedBodies& parkedBodies() const
    {
        return traffic.getWorld()->getParkedBodies();
    }

    const Movement::Car& car() const { return *driver.getCar(); }

    // Of the nearest car on the player's line, bumper to bumper. The direction is 1
    // for ahead and -1 for behind.
    const Body* nearest(double direction) const
    {
        auto* found = (const Body*) nullptr;

        for (auto& other: traffic.getBodies())
            if (gapTo(other, direction) > -1.0
                && (found == nullptr
                    || gapTo(other, direction) < gapTo(*found, direction)))
                found = &other;

        return found;
    }

    double gapTo(const Body& other, double direction) const
    {
        auto offset =
            Movement::PlanVector {other.pose.x - car().x, other.pose.z - car().z};
        auto axes = Movement::PlanAxes {car().yaw};

        if (std::abs(axes.acrossOf(offset)) > 1.5)
            return -std::numeric_limits<double>::infinity();

        return direction * axes.alongOf(offset) - other.halfLength
               - Movement::bodyOf(car()).halfLength;
    }

    bool hasHitTraffic() const
    {
        return driver.getCar() != nullptr && car().lastHit && car().lastHit->bodyId
               && *car().lastHit->bodyId < 0;
    }

    std::shared_ptr<const LoadedCity> place;
    View::Player player;
    View::Driver driver;
    CityTraffic traffic;

    double deepestOverlap = 0.0;
    double trafficMilliseconds = 0.0;
};

inline double speedOf(const Movement::Car& car)
{
    return std::hypot(car.speed, car.slide);
}

inline double speedOf(const Body& body)
{
    return std::hypot(body.velocity.x, body.velocity.z);
}

// Of any two moving cars, on their lanes or not.
inline double deepestOverlapInTraffic(const CityTraffic& traffic)
{
    auto deepest = 0.0;
    auto& bodies = traffic.getBodies();

    for (auto& body: bodies)
        for (auto& other: bodies)
            if (body.id < other.id && std::abs(body.pose.x - other.pose.x) < 10.0
                && std::abs(body.pose.z - other.pose.z) < 10.0)
                if (auto contact = Movement::contactBetween(body, other))
                    deepest = std::max(deepest, contact->depth);

    return deepest;
}

// Of a parked car that was hit with the traffic, or with any other parked car.
inline double deepestOverlapWithPushed(const Trip& trip)
{
    auto deepest = 0.0;

    for (auto& [car, parkingPlace]: trip.parkedBodies().getMoved())
    {
        auto others = trip.parkedBodies().near({car.pose.x, car.pose.z}, 8.0);
        others.addFrom(trip.traffic.getBodies());

        for (auto& other: others)
            if (other.id != car.id && std::abs(other.pose.x - car.pose.x) < 10.0
                && std::abs(other.pose.z - car.pose.z) < 10.0)
                if (auto contact = Movement::contactBetween(car, other))
                    deepest = std::max(deepest, contact->depth);
    }

    return deepest;
}
} // namespace PlayerInTrafficTests
