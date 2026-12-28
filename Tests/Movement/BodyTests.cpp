#include <blendiny/Movement/CarContact.h>
#include <blendiny/World/Surface.h>

#include <eacp/Core/Maths/Constants.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

using namespace nano;

namespace BodyTests
{
using namespace blendiny;
using namespace blendiny::Movement;
using eacp::Maths::nearlyEqual;

constexpr auto pi = std::numbers::pi;
constexpr auto eastwards = pi / 2.0;
constexpr auto carMass = 1860.0;
constexpr auto carHalfLength = 2.465;
constexpr auto oneFrame = 1.0 / 60.0;
constexpr auto fullThrottle = DriverInput {.throttle = 1.0};

// East of the terrain's grid, where its height is 0.
constexpr auto flatTile = World::TileKey {25, 0};
constexpr auto flatX = 4000.0;

// Drivable for 160 m each way, up to a wall that faces west.
CollisionWorld worldWithWallAt(double wallX)
{
    auto band = [](double west, double east)
    {
        return World::Ring {{(float) west, 0.f},
                            {(float) east, 0.f},
                            {(float) east, 160.f},
                            {(float) west, 160.f}};
    };

    auto layer = World::GroundLayer {};
    layer.surface = (int) World::Surface::Flags;
    layer.points = band(0.0, 160.0);
    layer.triangleIndices = {0, 2, 1, 0, 3, 2};

    auto tile = World::Tile {};
    tile.key = flatTile;
    tile.ground.add(layer);

    auto building = World::Building {};
    building.outline = band(flatX + wallX, flatX + 160.0);
    auto buildings = eacp::Vector<World::Building> {building};

    return {GroundLevels {eacp::Vector<World::Tile> {tile}},
            Footprints {{}, buildings},
            World::Terrain::embedded()};
}

const CollisionWorld& openWorld()
{
    static const auto world = worldWithWallAt(158.0);
    return world;
}

Car carAt(double x, double z, double yaw, double speed = 0.0)
{
    return {.x = flatX + x, .z = z, .yaw = yaw, .speed = speed};
}

Body carSizedBody(double x, double z, double yaw, double mass = 1490.0)
{
    return Body::box({flatX + x, z, yaw}, 2.3, 0.9, mass);
}

void drift(Body& body, double seconds)
{
    body.pose.x += body.velocity.x * seconds;
    body.pose.z += body.velocity.z * seconds;
    body.pose.yaw += body.spin * seconds;
}

struct Momentum
{
    explicit Momentum(std::initializer_list<Body> bodies)
    {
        for (auto& body: bodies)
        {
            x += body.mass * body.velocity.x;
            z += body.mass * body.velocity.z;
            angular += body.yawInertia * body.spin
                       + body.mass
                             * ((body.pose.x - flatX) * body.velocity.z
                                - body.pose.z * body.velocity.x);
            energy += 0.5 * body.mass
                          * (body.velocity.x * body.velocity.x
                             + body.velocity.z * body.velocity.z)
                      + 0.5 * body.yawInertia * body.spin * body.spin;
        }
    }

    bool isNearly(const Momentum& other) const
    {
        return nearlyEqual(x, other.x, 1e-4) && nearlyEqual(z, other.z, 1e-4)
               && nearlyEqual(angular, other.angular, 1e-2);
    }

    double x = 0.0;
    double z = 0.0;
    double angular = 0.0;
    double energy = 0.0;
};

auto tSeparateBoxes = test("Body/boxesApartDoNotTouch") = []
{
    auto body = carSizedBody(0.0, 0.0, 0.0);

    check(!contactBetween(body, carSizedBody(1.81, 0.0, 0.0)));
    check(!contactBetween(body, carSizedBody(0.0, 4.61, 0.0)));

    // Their bounding boxes overlap here, but the turned boxes do not.
    check(!contactBetween(carSizedBody(0.0, 0.0, pi / 4.0),
                          carSizedBody(2.0, 2.0, pi / 4.0)));
};

auto tNormal = test("Body/theNormalIsTheShortestWayOut") = []
{
    auto body = carSizedBody(0.0, 0.0, 0.0);

    auto side = contactBetween(body, carSizedBody(1.7, 1.0, 0.0));
    check(side.has_value());
    check(nearlyEqual(side->normal.x, -1.0, 1e-9));
    check(nearlyEqual(side->depth, 0.1, 1e-9));
    check(nearlyEqual(side->point.x, flatX + 0.85, 1e-9));

    // The middle of the sides they share, not of either box.
    check(nearlyEqual(side->point.z, 0.5, 1e-9));

    auto end = contactBetween(body, carSizedBody(0.5, -4.5, 0.0));
    check(end.has_value());
    check(nearlyEqual(end->normal.z, 1.0, 1e-9));
    check(nearlyEqual(end->point.x, flatX + 0.25, 1e-9));
};

auto tCornerPoint = test("Body/aTurnedBoxTouchesWithItsCorner") = []
{
    auto turned = carSizedBody(0.0, 0.0, pi / 4.0);
    auto reach = (2.3 + 0.9) * std::sqrt(0.5);
    auto below = carSizedBody(-1.0, reach + 2.29, 0.0);
    auto contact = contactBetween(turned, below);

    check(contact.has_value());
    check(nearlyEqual(contact->normal.z, -1.0, 1e-9));
    check(nearlyEqual(contact->point.x, flatX + (0.9 - 2.3) * std::sqrt(0.5), 1e-9));
};

auto tFirstTouch = test("Body/theFirstOfSeveralBodiesIsMet") = []
{
    auto body = carSizedBody(0.0, 0.0, eastwards);
    auto others = eacp::Vector<Body> {carSizedBody(6.0, 0.0, eastwards),
                                      carSizedBody(5.0, 0.0, eastwards),
                                      carSizedBody(5.5, 0.0, eastwards)};
    auto target = CarPose {flatX + 2.0, 0.0, eastwards};
    auto touch = firstTouch(body, target, others);

    check(touch.has_value());
    check(touch->index == 1);
    check(nearlyEqual(touch->clearShare, 0.2, 0.005));
    check(touch->clearShare <= 0.2);
    check(!firstTouch(body, {flatX + 0.3, 0.0, eastwards}, others));
};

auto tParting = test("Body/overlappingBodiesMayPart") = []
{
    auto body = carSizedBody(0.0, 0.0, eastwards);
    auto others = eacp::Vector<Body> {carSizedBody(4.4, 0.0, eastwards)};

    check(!firstTouch(body, {flatX - 0.1, 0.0, eastwards}, others));

    auto deeper = firstTouch(body, {flatX + 0.1, 0.0, eastwards}, others);
    check(deeper.has_value());
    check(deeper->clearShare == 0.0);
};

auto tMomentum = test("Body/twoFreeBoxesKeepTheirMomentum") = []
{
    auto random = std::minstd_rand {11};
    auto anyYaw = std::uniform_real_distribution {-pi, pi};
    auto anyPlace = std::uniform_real_distribution {-3.0, 3.0};
    auto anySpeed = std::uniform_real_distribution {-12.0, 12.0};
    auto anySpin = std::uniform_real_distribution {-2.0, 2.0};
    auto anyMass = std::uniform_real_distribution {900.0, 17000.0};
    auto numHits = 0;

    for (auto count = 0; count < 2000; ++count)
    {
        auto randomBody = [&]
        {
            auto body = carSizedBody(
                anyPlace(random), anyPlace(random), anyYaw(random), anyMass(random));
            body.velocity = {anySpeed(random), anySpeed(random)};
            body.spin = anySpin(random);
            return body;
        };

        auto body = randomBody();
        auto other = randomBody();
        auto contact = contactBetween(body, other);

        if (!contact)
            continue;

        auto closingBefore = closingSpeed(body, other, *contact);

        if (closingBefore == 0.0)
            continue;

        ++numHits;
        auto before = Momentum {body, other};
        auto impulse = contactImpulse(body, other, *contact, 0.0);
        body.push(impulse, contact->point);
        other.push({-impulse.x, -impulse.z}, contact->point);
        auto after = Momentum {body, other};

        check(after.isNearly(before));
        check(after.energy < before.energy);
        check(closingSpeed(body, other, *contact) < closingBefore);
    }

    check(numHits > 300);
};

auto tCarMomentum = test("Body/theCarGivesTheMomentumItLoses") = []
{
    for (auto offset: {0.0, 0.8, -1.4})
        for (auto otherSpeed: {-3.0, 0.0, 4.0})
        {
            auto car = carAt(50.0, 80.0, eastwards, 12.0);
            auto other = carSizedBody(54.7, 80.0 + offset, eastwards);
            other.velocity = {otherSpeed, 0.0};

            auto contact = contactBetween(bodyOf(car), other);
            check(contact.has_value());

            auto before = Momentum {bodyOf(car), other};
            collide(car, other, *contact, 0.0, oneFrame);
            auto after = Momentum {bodyOf(car), other};

            check(after.isNearly(before));
            check(after.energy < before.energy);
            check(car.speed < 12.0);
            check(other.velocity.x > otherSpeed);
        }
};

auto tSquareHit = test("Body/aSquareHitSpinsNeither") = []
{
    auto car = carAt(50.0, 80.0, eastwards, 10.0);
    auto other = carSizedBody(54.7, 80.0, eastwards, carMass);
    collide(car, other, *contactBetween(bodyOf(car), other), 0.0, oneFrame);

    constexpr auto bounce = 0.193;
    check(nearlyEqual(car.speed, 5.0 * (1.0 - bounce), 1e-6));
    check(nearlyEqual(other.velocity.x, 5.0 * (1.0 + bounce), 1e-6));
    check(nearlyEqual(car.spin, 0.0, 1e-9));
    check(nearlyEqual(other.spin, 0.0, 1e-9));
};

auto tCornerHit = test("Body/aHitAtACornerSpinsBoth") = []
{
    for (auto side: {-1.0, 1.0})
    {
        auto car = carAt(50.0, 80.0, eastwards, 10.0);
        auto other = carSizedBody(54.7, 80.0 + side * 1.4, eastwards);
        collide(car, other, *contactBetween(bodyOf(car), other), 0.0, oneFrame);

        // Both swing around the corners that met, in the same direction.
        check(side * car.spin > 0.3);
        check(side * other.spin > 0.3);
    }
};

auto tMass = test("Body/aLightBodyMovesMoreThanAHeavyOne") = []
{
    auto lastBodySpeed = 100.0;
    auto lastCarSpeed = 100.0;

    for (auto mass: {1490.0, 2890.0, 4800.0, 17400.0})
    {
        auto car = carAt(40.0, 80.0, eastwards, 12.0);
        auto bodies = eacp::Vector<Body> {carSizedBody(46.0, 80.0, eastwards, mass)};

        for (auto frame = 0; frame < 30; ++frame)
            car.advance({}, {}, openWorld(), bodies, 1.0 / 60.0);

        check(bodies[0].velocity.x > 0.5);
        check(bodies[0].velocity.x < lastBodySpeed);
        check(car.speed < lastCarSpeed);

        lastBodySpeed = bodies[0].velocity.x;
        lastCarSpeed = car.speed;
    }
};

auto tUnmovable = test("Body/anUnmovableBodyStopsTheCar") = []
{
    for (auto framesPerSecond: {15, 60, 120})
    {
        auto car = carAt(40.0, 80.0, eastwards, 12.0);
        auto bodies = eacp::Vector<Body> {
            carSizedBody(60.0, 80.0, eastwards, Body::unmovable)};

        for (auto frame = 0; frame < 6 * framesPerSecond; ++frame)
        {
            car.advance(
                fullThrottle, {}, openWorld(), bodies, 1.0 / framesPerSecond);
            check(!contactBetween(bodyOf(car), bodies[0]));
        }

        check(std::abs(car.speed) < 0.15);
        check(car.x + carHalfLength > flatX + 60.0 - 2.3 - 0.1);
        check(bodies[0].pose.x == flatX + 60.0);
        check(bodies[0].velocity.x == 0.0);
        check(car.lastHit && car.lastHit->bodyId == bodies[0].id);
    }
};

auto tGlancing = test("Body/theCarSlidesAlongAnUnmovableBody") = []
{
    constexpr auto angle = 0.2;
    constexpr auto closing = 4.0;
    constexpr auto bounce = 0.022 * closing;

    auto speed = closing / std::sin(angle);
    auto car = carAt(50.0, 80.0, eastwards + angle, speed);
    auto other = carSizedBody(52.0, 82.32, eastwards, Body::unmovable);
    auto contact = contactBetween(bodyOf(car), other);

    check(contact.has_value());
    check(nearlyEqual(contact->normal.z, -1.0, 1e-9));

    collide(car, other, *contact, 0.0, oneFrame);
    auto velocity = bodyOf(car).velocity;

    // It leaves with four fifths of the bounce and loses at most 23% along the side.
    check(nearlyEqual(velocity.z, -0.8 * bounce * closing, 1e-6));
    check(velocity.x < speed * std::cos(angle));
    check(velocity.x > 0.77 * speed * std::cos(angle) - 1e-6);
    check(car.spin < -1.0 && car.spin >= -1.94);
    check(other.velocity.x == 0.0 && other.spin == 0.0);
};

auto tStruckAtRest = test("Body/aParkedCarIsShovedByOneRunningIntoIt") = []
{
    auto car = carAt(50.0, 80.0, eastwards);
    auto bodies = eacp::Vector<Body> {carSizedBody(50.0, 70.0, 0.0)};
    bodies[0].velocity = {0.0, 8.0};

    for (auto frame = 0; frame < 120; ++frame)
    {
        car.advance({}, {}, openWorld(), bodies, 1.0 / 60.0);
        check(!contactBetween(bodyOf(car), bodies[0]));
        drift(bodies[0], 1.0 / 60.0);
    }

    check(car.z > 80.3);
    check(bodies[0].velocity.z < 6.0);
};

auto tKeepsLane = test("Body/oneThatKeepsItsLaneShovesTheCarButDoesNotLaunchIt") = []
{
    constexpr auto speed = 8.0;

    for (auto yaw: {0.0, eastwards, pi})
        for (auto mass: {1490.0, 4800.0})
            for (auto framesPerSecond: {15, 60, 120})
            {
                auto car = carAt(80.0, 40.0, yaw);
                auto bodies =
                    eacp::Vector<Body> {carSizedBody(80.0, 32.0, pi, mass)};
                auto& other = bodies[0];
                other.velocity = {0.0, speed};
                other.keepsLane = true;
                auto fastest = 0.0;

                for (auto frame = 0; frame < 3 * framesPerSecond; ++frame)
                {
                    auto place = other.pose;
                    car.advance({}, {}, openWorld(), bodies, 1.0 / framesPerSecond);
                    fastest = std::max(fastest, std::hypot(car.speed, car.slide));

                    check(!contactBetween(bodyOf(car), other));
                    check(other.pose.x == place.x && other.pose.z == place.z);
                    check(other.velocity.z <= speed && other.spin == 0.0);
                    check(std::abs(other.velocity.x) < 1e-9);
                    drift(other, 1.0 / framesPerSecond);
                }

                check(car.lastHit.has_value());
                check(fastest > 0.4 * speed);
                check(fastest < 1.03 * speed);
            }
};

auto tKeepsLaneAside = test("Body/oneThatKeepsItsLaneIsNotPushedAside") = []
{
    auto bus = carSizedBody(50.0, 50.0, 0.0, 4800.0);
    bus.keepsLane = true;
    bus.push({9000.0, -4800.0}, {bus.pose.x - 1.0, bus.pose.z + 2.0});

    check(nearlyEqual(bus.velocity.x, 0.0, 1e-9));
    check(nearlyEqual(bus.velocity.z, -1.0, 1e-9));
    check(bus.spin == 0.0);
};

auto tAgainstWall = test("Body/aBodyCannotPushTheCarIntoAWall") = []
{
    auto world = worldWithWallAt(100.0);
    auto car = carAt(97.7, 80.0, eastwards);
    auto bodies = eacp::Vector<Body> {carSizedBody(90.0, 80.0, eastwards, 11800.0)};
    bodies[0].velocity = {6.0, 0.0};

    check(canPlaceCar(world, car.pose()));

    for (auto frame = 0; frame < 180; ++frame)
    {
        car.advance({}, {}, world, bodies, 1.0 / 60.0);
        check(canPlaceCar(world, car.pose()));
        check(!contactBetween(bodyOf(car), bodies[0]));
        drift(bodies[0], 1.0 / 60.0);
    }
};

auto tNeverOverlap = test("Body/bodiesNeverStayInsideTheCar") = []
{
    auto random = std::minstd_rand {5};
    auto anyPlace = std::uniform_real_distribution {-14.0, 14.0};
    auto anyYaw = std::uniform_real_distribution {-pi, pi};
    auto anySpeed = std::uniform_real_distribution {-9.0, 9.0};
    auto anySteering = std::uniform_real_distribution {-1.0, 1.0};
    auto anyMass = std::uniform_real_distribution {900.0, 12000.0};
    auto numHits = 0;

    for (auto framesPerSecond: {15, 60, 120})
        for (auto drive = 0; drive < 60; ++drive)
        {
            auto car = carAt(80.0, 80.0, anyYaw(random), anySpeed(random));
            auto bodies = eacp::Vector<Body> {};

            for (auto id = 0; id < 8; ++id)
            {
                auto body = carSizedBody(80.0 + anyPlace(random),
                                         80.0 + anyPlace(random),
                                         anyYaw(random),
                                         anyMass(random));
                body.id = id;
                body.velocity = {anySpeed(random), anySpeed(random)};
                bodies.add(body);
            }

            auto input =
                DriverInput {.throttle = 1.0, .steering = anySteering(random)};

            for (auto frame = 0; frame < 3 * framesPerSecond; ++frame)
            {
                car.advance(input, {}, openWorld(), bodies, 1.0 / framesPerSecond);

                check(std::ranges::none_of(
                    bodies,
                    [&](const Body& body)
                    { return contactBetween(bodyOf(car), body).has_value(); }));
                check(canPlaceCar(openWorld(), car.pose()));
                check(std::isfinite(car.x + car.z + car.speed + car.spin));

                for (auto& body: bodies)
                    drift(body, 1.0 / framesPerSecond);
            }

            numHits += car.lastHit ? 1 : 0;
        }

    check(numHits > 100);
};

auto tEmpty = test("Body/noBodiesChangeNothing") = []
{
    auto world = worldWithWallAt(100.0);

    for (auto yaw: {0.15, 0.8, eastwards})
    {
        auto car = carAt(96.0, 150.0, yaw, 14.0);
        auto alone = car;
        auto far = car;
        auto farBodies = eacp::Vector<Body> {carSizedBody(20.0, 20.0, 0.0)};
        auto input = DriverInput {.throttle = 0.6, .steering = -0.1};

        for (auto frame = 0; frame < 400; ++frame)
        {
            alone.advance(input, {}, world, 1.0 / 60.0);
            car.advance(input, {}, world, std::span<Body> {}, 1.0 / 60.0);
            far.advance(input, {}, world, farBodies, 1.0 / 60.0);

            for (auto& other: {car, far})
            {
                check(other.x == alone.x && other.z == alone.z);
                check(other.yaw == alone.yaw && other.spin == alone.spin);
                check(other.speed == alone.speed && other.slide == alone.slide);
            }
        }

        check(alone.lastHit.has_value());
    }
};
} // namespace BodyTests
