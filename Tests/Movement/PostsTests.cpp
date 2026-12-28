#include <blendiny/Movement/Boarding.h>
#include <blendiny/Movement/CarContact.h>
#include <blendiny/Movement/Walker.h>
#include <blendiny/World/Surface.h>

#include <eacp/Core/Maths/Constants.h>
#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace PostsTests
{
using namespace nano;
using namespace blendiny;
using namespace blendiny::Movement;
using eacp::Maths::nearlyEqual;

using PostList = eacp::Vector<Post>;

constexpr auto quarterTurn = std::numbers::pi / 2.0;
constexpr auto frameSeconds = 1.0 / 60.0;
constexpr auto radius = 0.186;
constexpr auto clearance = CollisionWorld::postClearance;

constexpr auto carHalfLength = 2.465;
constexpr auto carHalfWidth = 1.0;

// The middle of the tile below.
constexpr auto middle = PlanVector {4080.0, 80.0};

Post postAt(double right, double back)
{
    return {{middle.x + right, middle.z + back}, radius};
}

// A tile of road, east of the terrain's grid, where the terrain's height is 0. Its
// wall runs along z, facing the middle from `wallDistance` to the east.
CollisionWorld roadWith(const PostList& posts, double wallDistance = 40.0)
{
    auto road = World::GroundLayer {};
    road.surface = (int) World::Surface::Asphalt;
    road.points = {{0.f, 0.f}, {160.f, 0.f}, {160.f, 160.f}, {0.f, 160.f}};
    road.triangleIndices = {0, 2, 1, 0, 3, 2};

    auto west = (float) (middle.x + wallDistance);
    auto building = World::Building {};
    building.outline = {
        {west, 20.f}, {west + 20.f, 20.f}, {west + 20.f, 140.f}, {west, 140.f}};

    auto tile = World::Tile {};
    tile.key = {25, 0};
    tile.ground = {road};
    tile.buildings = {building};

    auto tiles = eacp::Vector<World::Tile> {tile};
    auto world = CollisionWorld {
        GroundLevels {tiles}, Footprints {tiles}, World::Terrain::embedded()};
    world.setPosts(Posts {posts});
    return world;
}

// Starts south of the middle and walks north.
struct Walk
{
    Walk(const CollisionWorld& world, double right, double run, double seconds)
        : walker(world, {middle.x + right, middle.z + 2.0})
    {
        auto input = WalkerInput {.forward = 1.0, .run = run};

        for (auto elapsed = 0.0; elapsed < seconds; elapsed += frameSeconds)
        {
            auto before = walker.getPosition();
            walker.update(world, input, frameSeconds);
            auto after = walker.getPosition();

            entered |= world.getPosts().isWithin(after, clearance - 0.011);
            wentBack |= after.z > before.z + 1e-6;
            lastMove = std::hypot(after.x - before.x, after.z - before.z);

            if (after.z > middle.z - 1.0)
                secondsToPass = elapsed + frameSeconds;
        }
    }

    bool hasPassed() const { return walker.getPosition().z < middle.z - 1.0; }

    Walker walker;
    bool entered = false;
    bool wentBack = false;
    double lastMove = 0.0;
    double secondsToPass = 0.0;
};

auto tGrid = test("Posts/findsTheSameAsLookingAtEveryPost") = []
{
    auto list = PostList {};

    for (auto index = 0; index < 400; ++index)
        list.add({{std::fmod(index * 37.77, 300.0) - 150.0,
                   std::fmod(index * 91.13, 500.0) - 100.0},
                  0.1 + 0.01 * (index % 30)});

    auto posts = Posts {list};
    check(posts.size() == 400);

    for (auto index = 0; index < 500; ++index)
    {
        auto point = PlanVector {std::fmod(index * 17.31, 340.0) - 170.0,
                                 std::fmod(index * 71.97, 540.0) - 120.0};
        auto numNear = 0;

        for (auto& post: list)
            numNear +=
                std::hypot(post.position.x - point.x, post.position.z - point.z)
                <= post.radius + 9.0;

        check(posts.near(point, 9.0).size() == numNear);
        check(posts.isWithin(point, 9.0) == (numNear > 0));
    }
};

auto tWalkersOnly = test("Posts/thoseThatCarsPassStillStopWalkers") = []
{
    auto posts = Posts {
        PostList {{.position = {10.0, 20.0}, .radius = 0.1, .stopsCars = false}}};
    auto car = Body {.pose = {10.0, 20.0}, .halfLength = 2.4, .halfWidth = 0.9};

    check(posts.isWithin({10.0, 20.0}, 0.0));
    check(posts.pushOut({10.05, 20.0}, 0.19).x > 10.28);
    check(posts.near({10.0, 20.0}, 5.0).empty());
    check(!posts.overlap(car));
};

auto tNone = test("Posts/noneAreFoundWhereThereAreNone") = []
{
    auto none = Posts {};
    check(!none.isWithin(middle, 5.0));
    check(none.near(middle, 100.0).empty());
    check(none.pushOut(middle, 1.0).x == middle.x);
    check(!none.overlap(bodyOf({.x = middle.x, .z = middle.z})));
};

auto tContact = test("Posts/aCarMeetsThemWithSidesAndCorners") = []
{
    auto car = bodyOf({.x = middle.x, .z = middle.z});
    auto contactWith = [&](double right, double back)
    {
        auto near = Posts {{postAt(right, back)}}.near(middle, 6.0);
        check(near.size() == 1);
        return contactBetween(car, near[0]);
    };

    auto front = contactWith(0.3, -carHalfLength - 0.1);
    check(front && nearlyEqual(front->normal.z, 1.0, 1e-9));
    check(front && nearlyEqual(front->depth, radius - 0.1, 1e-9));
    check(front && nearlyEqual(front->point.x, middle.x + 0.3, 1e-9));

    auto side = contactWith(-carHalfWidth - 0.1, 1.0);
    check(side && nearlyEqual(side->normal.x, 1.0, 1e-9));

    auto corner = contactWith(carHalfWidth + 0.1, -carHalfLength - 0.1);
    check(corner && nearlyEqual(corner->normal.x, -std::sqrt(0.5), 1e-9));
    check(corner && nearlyEqual(corner->normal.z, std::sqrt(0.5), 1e-9));
    check(!contactWith(carHalfWidth + 0.14, -carHalfLength - 0.14));

    auto inside = contactWith(carHalfWidth - 0.1, 0.5);
    check(inside && nearlyEqual(inside->normal.x, -1.0, 1e-9));
    check(inside && nearlyEqual(inside->depth, radius + 0.1, 1e-9));
};

auto tRound = test("Posts/aWalkerGetsRoundOneHeadOnAndOffCentre") = []
{
    auto world = roadWith({postAt(0.0, 0.0)});
    auto empty = roadWith({});

    for (auto run: {0.0, 1.0})
        for (auto offCentre: {0.0, 0.0001, 0.01, -0.01, 0.1, -0.2, 0.3, -0.37, 0.5})
        {
            auto walk = Walk {world, offCentre, run, 3.0};
            auto free = Walk {empty, offCentre, run, 3.0};

            if (offCentre >= 0.0)
                eacp::LOG(run > 0.0 ? "Running " : "Walking ",
                          offCentre,
                          " m off centre loses ",
                          walk.secondsToPass - free.secondsToPass,
                          " s");

            check(walk.hasPassed());
            check(!walk.entered && !walk.wentBack);
            check(walk.secondsToPass - free.secondsToPass < 0.35);

            auto sideways = walk.walker.getPosition().x - middle.x;
            check(offCentre == 0.0 || sideways * offCentre > 0.0);
            check(std::abs(sideways)
                  < std::max(std::abs(offCentre), radius + clearance) + 0.01);
        }
};

auto tJump = test("Posts/nobodyJumpsThroughOne") = []
{
    auto world = roadWith({postAt(0.0, 0.0)});
    auto walker = Walker {world, {middle.x + 0.05, middle.z + 1.5}};

    for (auto frame = 0; frame < 120; ++frame)
    {
        walker.update(
            world, {.forward = 1.0, .run = 1.0, .jump = true}, frameSeconds);
        check(!world.getPosts().isWithin(walker.getPosition(), clearance - 0.011));
    }

    check(walker.getPosition().z < middle.z - 3.0);
};

auto tWall = test("Posts/aWalkerPassesBetweenOneAndAWallWhereThereIsRoom") = []
{
    auto needed = clearance + CollisionWorld::wallClearance;

    for (auto gap: {0.44, 0.5, 0.8, 1.5})
    {
        auto world = roadWith({postAt(0.0, 0.0)}, radius + gap);
        auto between = radius + clearance + (gap - needed) / 2.0;
        auto walk = Walk {world, between, 0.0, 4.0};

        check(walk.hasPassed() && !walk.entered);
        check(walk.walker.getPosition().x > middle.x);
    }

    for (auto gap: {0.02, 0.2, 0.4})
        for (auto run: {0.0, 1.0})
        {
            auto world = roadWith({postAt(0.0, 0.0)}, radius + gap);
            auto right = radius + gap - CollisionWorld::wallClearance;
            auto walk = Walk {world, right, run, 4.0};
            eacp::LOG("In a gap of ",
                      gap,
                      " m the last frame moves ",
                      walk.lastMove,
                      " m, past: ",
                      walk.hasPassed());

            check(!walk.entered);
            check(walk.hasPassed() || walk.lastMove < 0.002);

            auto& walker = walk.walker;
            auto before = walker.getPosition();

            for (auto frame = 0; frame < 60; ++frame)
                walker.update(world, {.forward = -1.0}, frameSeconds);

            auto left = std::abs(walker.getPosition().z - before.z);
            check(walk.hasPassed() || left > 1.5);
        }
};

auto tTrapped = test("Posts/aWalkerInsideOneComesOut") = []
{
    auto world = roadWith({postAt(0.0, 0.0)});

    for (auto right: {0.0, 0.05})
    {
        auto walker = Walker {world, {middle.x + right, middle.z}};
        walker.update(world, {.forward = 1.0}, frameSeconds);
        check(!world.getPosts().isWithin(walker.getPosition(), clearance - 0.011));
    }
};

auto tStanding = test("Posts/nobodyStartsStandingInOne") = []
{
    auto world = roadWith({postAt(0.0, 0.0)});

    for (auto x = -0.6; x <= 0.6; x += 0.05)
    {
        auto wanted = PlanVector {middle.x + x, middle.z + 0.03}.rounded();
        auto place = findStandingPlace(world, wanted);

        check(place.has_value());
        check(place
              && !world.getPosts().isWithin({place->position.x, place->position.z},
                                            0.249));
        check(std::abs(x) < 0.45 || (place && place->position == wanted));
    }
};

auto tAppears = test("Posts/aCarForThePlayerAppearsClearOfThem") = []
{
    auto street = World::StreetSegment {};
    street.start = {(float) middle.x, 155.f};
    street.end = {(float) middle.x, 5.f};
    street.halfWidth = 6.f;
    street.direction = World::TravelDirection::StartToEnd;

    auto tile = World::Tile {};
    tile.streets = {street};
    auto tiles = eacp::Vector<World::Tile> {tile};
    auto streets = PickupStreets {tiles};
    auto walker = PlanVector {middle.x + 9.0, middle.z};

    for (auto back: {-2.0, 0.0, 1.0, 2.4})
    {
        auto world = roadWith({postAt(0.0, back)});
        auto place = streets.findPlaceForCar(world, walker, 0.0);
        check(place.has_value());

        if (place)
            check(!world.getPosts().overlap(
                bodyOf({.x = place->x, .z = place->z, .yaw = place->yaw})));
    }
};

struct Drive
{
    Drive(const PostList& posts, const Car& start)
        : world(roadWith(posts))
        , car(start)
    {
    }

    void run(const DriverInput& input, double seconds, double frame = frameSeconds)
    {
        for (auto elapsed = 0.0; elapsed < seconds; elapsed += frame)
        {
            auto before = car;
            auto near = world.getPosts().near({car.x, car.z}, 6.0);
            car.advance(input, {}, world, std::span {near}, frame);

            auto speed = std::hypot(before.speed, before.slide);
            auto fastest = std::max(speed, std::hypot(car.speed, car.slide));
            auto moved = std::hypot(car.x - before.x, car.z - before.z);
            leaped |= moved > (fastest + 0.5) * frame + 0.01;
            gainedSpeed |= fastest > speed + 5.4 * frame + 0.01;
            overlapped |= world.getPosts().overlap(bodyOf(car));

            // Further on, the car can also meet the wall or the tile's edge.
            if (car.lastHit && car.lastHit->bodyId >= Posts::firstId
                && !speedAfterHit)
                speedAfterHit =
                    std::copysign(std::hypot(car.speed, car.slide), car.speed);
        }
    }

    CollisionWorld world;
    Car car;
    bool leaped = false;
    bool gainedSpeed = false;
    bool overlapped = false;
    std::optional<double> speedAfterHit;
};

// Drives north at a post in the middle, whose middle is to the right of the car's.
Drive driveAt(double speed, double offCentre, double yaw = 0.0)
{
    auto start = Car {.x = middle.x - offCentre - 12.0 * std::sin(yaw),
                      .z = middle.z + 12.0 * std::cos(yaw),
                      .yaw = yaw,
                      .speed = speed};
    return Drive {{postAt(0.0, 0.0)}, start};
}

auto tHeadOnCar = test("Posts/thePlayersCarStopsHeadOnAtAnySpeed") = []
{
    for (auto speed: {3.0, 15.0, 24.0})
        for (auto offCentre: {0.0, 0.3})
        {
            auto drive = driveAt(speed, offCentre);
            drive.run({.throttle = 0.4}, 6.0);
            auto rest = drive.car;
            drive.run({.throttle = 0.4}, 1.0);

            eacp::LOG("At ",
                      speed,
                      " m/s, ",
                      offCentre,
                      " m off centre: leaves the hit at ",
                      drive.speedAfterHit.value_or(99.0),
                      " m/s, rests ",
                      rest.z - carHalfLength - radius - middle.z,
                      " m from the post, turned by ",
                      rest.yaw,
                      ", then moves ",
                      std::hypot(drive.car.x - rest.x, drive.car.z - rest.z),
                      " m in a second");

            check(drive.speedAfterHit.has_value());
            check(!drive.overlapped && !drive.leaped && !drive.gainedSpeed);
            check(drive.speedAfterHit && std::abs(*drive.speedAfterHit) < 4.7);

            if (offCentre == 0.0)
            {
                check(std::hypot(drive.car.x - rest.x, drive.car.z - rest.z) < 0.02);
                check(rest.z > middle.z + carHalfLength + radius - 0.001);
            }
        }
};

auto tSweep = test("Posts/noOffsetSpeedOrFrameLetsTheCarThrough") = []
{
    auto numHits = 0;

    for (auto frame: {1.0 / 130.0, frameSeconds, 0.1})
        for (auto speed: {3.0, 15.0, 24.0})
            for (auto yaw: {0.0, 0.7})
                for (auto step = -13; step <= 13; ++step)
                {
                    auto offCentre = step * 0.1;
                    auto drive = driveAt(speed, offCentre / std::cos(yaw), yaw);
                    drive.run({.throttle = 0.5}, 4.0, frame);

                    auto isInTheWay = std::abs(offCentre) < carHalfWidth + radius;
                    check(drive.speedAfterHit.has_value() == isInTheWay);
                    check(!drive.overlapped && !drive.leaped && !drive.gainedSpeed);
                    numHits += isInTheWay;
                }

    check(numHits > 300);
};

auto tGlance = test("Posts/thePlayersCarGlancesOffWithItsCorner") = []
{
    for (auto speed: {3.0, 15.0, 24.0})
        for (auto offCentre: {1.13, 1.17})
        {
            auto drive = driveAt(speed, offCentre);
            drive.run({.throttle = 0.4}, 6.0);
            eacp::LOG("A corner ",
                      offCentre,
                      " m off centre at ",
                      speed,
                      " m/s keeps ",
                      drive.speedAfterHit.value_or(0.0),
                      " m/s and ends ",
                      middle.z - drive.car.z,
                      " m past the post, turned by ",
                      drive.car.yaw);

            check(drive.speedAfterHit && *drive.speedAfterHit > 0.35 * speed);
            check(drive.car.z < middle.z - 3.0);
            check(!drive.overlapped && !drive.leaped);
        }
};

auto tBackOff = test("Posts/thePlayersCarBacksAwayFromOne") = []
{
    auto drive = driveAt(15.0, 0.0);
    drive.run({.throttle = 0.5}, 3.0);
    auto rest = drive.car;
    drive.run({.brake = 1.0}, 3.0);

    check(drive.car.z > rest.z + 3.0);
    check(!drive.overlapped);
};
} // namespace PostsTests
