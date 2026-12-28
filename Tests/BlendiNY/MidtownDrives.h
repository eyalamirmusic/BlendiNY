#pragma once

#include "PlayerTrip.h"

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <random>

namespace PlayerInTrafficTests
{
// Closer to a moving car than anyone may get out or a new car may appear.
inline bool isTooCloseToTraffic(const CityTraffic& traffic, const Body& body)
{
    return std::ranges::any_of(
        traffic.getBodies(),
        [&](Body other)
        {
            other.halfLength += 1.5;
            other.halfWidth += 0.44;
            return Movement::contactBetween(body, other).has_value();
        });
}

inline Body bodyOfWalker(const View::Player& player)
{
    auto& eye = player.getCamera().getPosition();
    return {.pose = {eye.x, eye.z}};
}

struct FrameCost
{
    void add(double newMilliseconds)
    {
        milliseconds += newMilliseconds;
        ++numFrames;
    }

    double microseconds() const
    {
        return 1000.0 * milliseconds / std::max(1, numFrames);
    }

    double milliseconds = 0.0;
    int numFrames = 0;
};

// Random drives through midtown. Each starts with untouched traffic and ends when the
// streets are in order again. The same seed always gives the same drives.
struct MidtownDrives
{
    MidtownDrives(int count, unsigned seed)
        : random(seed)
    {
        for (auto index = 0; index < count; ++index)
            drive(index % 2 == 0 ? 60.0 : 25.0);
    }

    void drive(double framesPerSecond)
    {
        auto start = PointXZ {-500.f + 400.f * (float) any(random),
                              -3900.f + 500.f * (float) any(random)};
        auto trip = Trip {city(), start, (float) (3.0 * any(random))};
        trip.run(5.0);
        trip.frame(seatKey);

        if (!trip.driver.isDriving())
            return;

        ++numDrives;
        nano::check(
            !isTooCloseToTraffic(trip.traffic, Movement::bodyOf(trip.car())));
        steerAtRandom(trip, framesPerSecond);
        deepestOwn = std::max(deepestOwn, trip.deepestOverlap);
        trip.frame(seatKey);

        for (auto count = 0; count < 300 && trip.driver.isDriving(); ++count)
            trip.frame();

        if (trip.driver.isDriving())
            return;

        ++numWaysOut;
        nano::check(!isTooCloseToTraffic(trip.traffic, bodyOfWalker(trip.player)));
        leaveBehind(trip);
    }

    void steerAtRandom(Trip& trip, double framesPerSecond)
    {
        auto controls = DriverControls {};

        for (auto count = 0; count < 40.0 * framesPerSecond; ++count)
        {
            if (count % 30 == 0)
            {
                auto choice = any(random);
                controls.pedals = choice > -0.7 ? 1.0 : -1.0;
                controls.handbrake = choice > 0.8;
                controls.steering = 0.4 * std::pow(any(random), 3.0);
            }

            auto before = speedOf(trip.car());
            auto hadHit =
                trip.hasHitTraffic() ? trip.car().lastHit->secondsAgo : 9.0;
            trip.frame(controls, 1.0 / framesPerSecond);
            auto isNewHit =
                trip.hasHitTraffic() && trip.car().lastHit->secondsAgo < hadHit;
            numHits += isNewHit;

            if (isNewHit)
                fastestPush = std::max(fastestPush, speedOf(trip.car()) - before);

            measure(trip);
        }
    }

    void measure(const Trip& trip)
    {
        auto struck = trip.traffic.struckCarCount();
        auto overlap = deepestOverlapInTraffic(trip.traffic);
        (struck > 0 ? withStruck : withoutStruck).add(trip.trafficMilliseconds);
        mostStruck = std::max(mostStruck, struck);
        deepestStruck = std::max(deepestStruck, overlap);
        framesWithOverlap += overlap > 0.05;
        deepestPushed = std::max(deepestPushed, deepestOverlapWithPushed(trip));

        for (auto& body: trip.traffic.getBodies())
        {
            fastestStruck = std::max(fastestStruck, speedOf(body));
            fastestSpin = std::max(fastestSpin, std::abs(body.spin));
        }
    }

    void leaveBehind(Trip& trip)
    {
        numStruck += trip.traffic.struckCarCount();
        numPushed += trip.parkedBodies().getMoved().size();

        // Far enough for the player's car to go away, and near enough for the rest
        // to stay.
        auto camera = View::FlyingCamera {trip.player.getCamera()};
        auto eye = camera.getPosition();
        camera.setPosition({eye.x + 100.f, eye.y + 40.f, eye.z});
        trip.player.flyFrom(camera);
        auto secondsHeldUp = trip.runUntilNoneIsStruck(120.0);
        nano::check(trip.driver.getCar() == nullptr);
        numHeldUp += trip.traffic.struckCarCount();

        // A pushed car can lie in the lane of one that was struck.
        auto farAway = View::CameraPose {.position = {eye.x + 5000.f, eye.y, eye.z}};

        for (auto count = 0; count < 5; ++count)
        {
            trip.traffic.putBackParkedCars(Sight {farAway, 1.f});
            trip.frame();
        }

        nano::check(trip.parkedBodies().getMoved().empty());
        trip.runUntilNoneIsStruck(30.0);
        numLeftBehind += trip.traffic.struckCarCount();

        eacp::LOG("After drive ",
                  numDrives,
                  ": ",
                  numHits,
                  " hits, ",
                  numPushed,
                  " parked cars pushed, ",
                  numStruck,
                  " cars off their lanes; the last ones took ",
                  secondsHeldUp,
                  " s to return, ",
                  numHeldUp,
                  " did not");
    }

    void log() const
    {
        eacp::LOG("Struck cars reached ",
                  fastestStruck,
                  " m/s and ",
                  fastestSpin,
                  " rad/s, at most ",
                  mostStruck,
                  " at once, overlap ",
                  deepestStruck,
                  " m, over 5 cm in ",
                  framesWithOverlap,
                  " frames");
        eacp::LOG(numStruck,
                  " were off their lanes at the end of a drive, ",
                  numHeldUp,
                  " two minutes later, and ",
                  numLeftBehind,
                  " once the pushed cars were put back");
        eacp::LOG(numPushed,
                  " parked cars were pushed out of their places, overlap ",
                  deepestPushed,
                  " m");
        eacp::LOG("The traffic takes ",
                  withStruck.microseconds(),
                  " us a frame with struck cars and ",
                  withoutStruck.microseconds(),
                  " us without");
        eacp::LOG(numHits,
                  " hits in ",
                  numDrives,
                  " drives, the hardest of which gave ",
                  fastestPush,
                  " m/s; the player's car was up to ",
                  deepestOwn,
                  " m inside another");
    }

    // However many drives there were.
    void checkNothingWentWrong() const
    {
        nano::check(deepestOwn == 0.0);
        nano::check(numHeldUp < 3);
        nano::check(numLeftBehind == 0);
        nano::check(deepestPushed < 0.05);
        nano::check(deepestStruck < 0.05);
        nano::check(fastestStruck < 24.0);
        nano::check(fastestPush < 3.0);
        nano::check(numWaysOut == numDrives);
    }

    std::minstd_rand random;
    std::uniform_real_distribution<double> any {-1.0, 1.0};

    int numDrives = 0;
    int numWaysOut = 0;
    int numHits = 0;
    int numPushed = 0;

    // Off their lanes when a drive ends, two minutes later, and once the pushed cars
    // are back in their places.
    int numStruck = 0;
    int numHeldUp = 0;
    int numLeftBehind = 0;

    int mostStruck = 0;
    int framesWithOverlap = 0;
    double fastestPush = 0.0;
    double fastestStruck = 0.0;
    double fastestSpin = 0.0;

    // Of the player's car, a struck one and a pushed one with any other.
    double deepestOwn = 0.0;
    double deepestStruck = 0.0;
    double deepestPushed = 0.0;
    FrameCost withStruck;
    FrameCost withoutStruck;
};
} // namespace PlayerInTrafficTests
