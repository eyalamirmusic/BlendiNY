#include <blendiny/City/ParkedCars.h>
#include <blendiny/City/SolidPosts.h>
#include <blendiny/Movement/CarContact.h>
#include <blendiny/Render/SignalInstance.h>
#include <blendiny/View/Driver.h>
#include <blendiny/World/Angles.h>
#include <blendiny/World/SohoSignals.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <limits>
#include <numbers>

namespace SolidPostsTests
{
using namespace nano;
using namespace blendiny;
using namespace blendiny::Movement;
using eacp::LOG;

constexpr auto frameSeconds = 1.0 / 60.0;
constexpr auto poleRadius = (double) Render::SignalPost::poleRadius;
constexpr auto roomToPass =
    CollisionWorld::postClearance + CollisionWorld::wallClearance;

double millisecondsOf(auto&& work)
{
    auto start = std::chrono::steady_clock::now();
    work();
    auto elapsed = std::chrono::steady_clock::now() - start;
    return std::chrono::duration<double, std::milli> {elapsed}.count();
}

struct City
{
    City()
    {
        World::addSohoSignals(tiles);

        auto cars = blendiny::City::parkedCarsOf(
            tiles, World::CurbFleet::embedded(), withPoles);
        auto bodies = blendiny::City::bodiesOf(cars);
        auto parked = ParkedBodies {bodies};
        withPoles.setParkedBodies(parked);
        withoutPoles.setParkedBodies(parked);

        withFurniture.setParkedBodies(parked);

        auto milliseconds = millisecondsOf(
            [&] { withFurniture.setPosts(blendiny::City::solidPostsOf(tiles)); });
        LOG("Making the poles and the furniture solid took ", milliseconds, " ms");

        auto poleTile = World::Tile {};

        for (auto& tile: tiles)
            for (auto& furniture: tile.furniture)
                if (furniture.kind == World::FurnitureKind::Signal)
                {
                    poles.add({furniture.position.x, furniture.position.z});
                    poleTile.furniture.add(furniture);
                }

        withPoles.setPosts(
            blendiny::City::solidPostsOf(eacp::Vector<World::Tile> {poleTile}));
    }

    eacp::Vector<World::Tile> tiles = World::TileArchive::embedded().loadAll();
    CollisionWorld withPoles =
        CollisionWorld::ofCity(tiles, World::CityPlan::embedded());
    CollisionWorld withoutPoles =
        CollisionWorld::ofCity(tiles, World::CityPlan::embedded());

    // The poles too.
    CollisionWorld withFurniture = withoutPoles;

    PickupStreets streets {tiles};
    eacp::Vector<PlanVector> poles;
};

const City& city()
{
    static const auto shared = City {};
    return shared;
}

const Posts& posts()
{
    return city().withPoles.getPosts();
}

PlanVector moved(PlanVector point, PlanVector direction, double distance)
{
    return {point.x + direction.x * distance, point.z + direction.z * distance};
}

double distanceBetween(PlanVector a, PlanVector b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

// Whether someone can be there without being pushed away.
bool isFree(const CollisionWorld& world, PlanVector point)
{
    auto rounded = point.rounded();
    auto floor = world.floorHeight(rounded);

    if (!world.canStand(rounded, floor))
        return false;

    return distanceBetween(world.translate(point, {}, floor), point) < 1e-4;
}

// Whether something blocks a walker that far from the pole's surface.
bool isAnythingAround(PlanVector pole, double gap)
{
    constexpr auto numDirections = 48;
    constexpr auto lowestFeet = std::numeric_limits<float>::lowest();
    auto& world = city().withoutPoles;

    for (auto index = 0; index < numDirections; ++index)
    {
        auto axes = PlanAxes {2.0 * std::numbers::pi * index / numDirections};
        auto point = moved(pole, axes.forward, poleRadius + gap);

        if (!world.canStand(point.rounded(), lowestFeet)
            || world.getParkedBodies().isWithin(point, 0.0))
            return true;
    }

    return false;
}

// From the pole's surface to the nearest thing that blocks a walker, up to 2 m.
// Whatever starts between two coarse rings is assumed to reach the outer one.
double gapBeside(PlanVector pole)
{
    constexpr auto metresPerRing = 0.02;
    constexpr auto numRings = 100;
    constexpr auto ringsPerCoarseRing = 5;

    for (auto coarse = 0; coarse <= numRings; coarse += ringsPerCoarseRing)
    {
        if (!isAnythingAround(pole, coarse * metresPerRing))
            continue;

        for (auto ring = std::max(0, coarse - ringsPerCoarseRing + 1); ring < coarse;
             ++ring)
            if (isAnythingAround(pole, ring * metresPerRing))
                return ring * metresPerRing;

        return coarse * metresPerRing;
    }

    return numRings * metresPerRing;
}

struct Path
{
    PlanVector end() const { return moved(start, axes.forward, length); }

    PlanVector start;
    PlanAxes axes;
    double length = 0.0;
};

struct Outcome
{
    bool arrived = false;
    bool enteredAPole = false;
};

Outcome walkAlong(const CollisionWorld& world, const Path& path)
{
    auto walker = Walker {world, path.start};
    auto input = WalkerInput {.forward = 1.0, .run = 1.0, .yaw = 0.0};
    input.yaw = std::atan2(path.axes.forward.x, -path.axes.forward.z);

    auto outcome = Outcome {};
    auto numFrames =
        (int) ((path.length / Walker::runSpeed + 0.5) / frameSeconds) + 1;

    for (auto frame = 0; frame < numFrames && !outcome.arrived; ++frame)
    {
        walker.update(world, input, frameSeconds);

        auto position = walker.getPosition();
        auto offset =
            PlanVector {position.x - path.start.x, position.z - path.start.z};
        outcome.arrived = path.axes.alongOf(offset) >= path.length;
        outcome.enteredAPole |= world.getPosts().isWithin(
            position, CollisionWorld::postClearance - 0.011);
    }

    return outcome;
}

auto tAll = test("SolidPosts/everyDrawnPoleIsSolid") = []
{
    LOG(posts().size(), " poles");
    check(posts().size() == city().poles.size());
    check(posts().size() > 8640);

    for (auto& pole: city().poles)
    {
        check(posts().isWithin(pole, -poleRadius + 0.001));
        check(!posts().near(pole, 0.0).empty());
    }
};

struct CrossingWalks
{
    int numWalks = 0;
    int numOnPaint = 0;
    int numEntered = 0;
    int numBlocked = 0;
};

// Straight over every crossing of the city, three times.
CrossingWalks walkOverCrossings(const CollisionWorld& world)
{
    constexpr auto beyondKerb = 1.0;

    auto& posts = world.getPosts();
    auto [numWalks, numOnPaint, numEntered, numBlocked] = CrossingWalks {};

    for (auto& tile: city().tiles)
        for (auto& marking: tile.roadMarkings)
        {
            if (marking.type != World::MarkingType::Crosswalk)
                continue;

            auto acrossRoad = World::localXAxis(marking.yaw);
            auto axes = PlanAxes {std::atan2(acrossRoad.x, -acrossRoad.z)};
            auto centre = PlanVector {marking.centre.x, marking.centre.z};
            auto halfWalk = marking.width / 2.0 + beyondKerb;

            for (auto& pole: posts.near(centre, halfWalk))
            {
                auto offset =
                    PlanVector {pole.pose.x - centre.x, pole.pose.z - centre.z};
                numOnPaint +=
                    std::abs(axes.alongOf(offset)) < marking.width / 2.0
                    && std::abs(axes.acrossOf(offset)) < marking.length / 2.0;
            }

            for (auto side: {-0.3, 0.0, 0.3})
            {
                auto middle = moved(centre, axes.right, side * marking.length);
                auto path = Path {
                    moved(middle, axes.forward, -halfWalk), axes, 2 * halfWalk};

                if (!isFree(city().withoutPoles, path.start)
                    || posts.isWithin(path.start, CollisionWorld::postClearance))
                    continue;

                ++numWalks;
                auto outcome = walkAlong(world, path);
                numEntered += outcome.enteredAPole;

                if (outcome.arrived || !walkAlong(city().withoutPoles, path).arrived)
                    continue;

                ++numBlocked;
                LOG("Something blocks the crossing at ", middle.x, ", ", middle.z);
            }
        }

    LOG(numWalks,
        " walks over crossings, ",
        numBlocked,
        " blocked; ",
        numOnPaint,
        " posts stand on a crossing's paint");

    return {numWalks, numOnPaint, numEntered, numBlocked};
}

auto tCrossings = test("PolesInTheWay/noPoleBlocksACrossing") = []
{
    auto walks = walkOverCrossings(city().withPoles);
    check(walks.numWalks > 10000);
    check(walks.numEntered == 0);
    check(walks.numBlocked == 0);
};

// A walker who never steers can be held up by a bench or a pair of posts.
auto tFurnishedCrossings =
    test("PolesInTheWay/furnitureHoldsUpFewStraightWalksOverCrossings") = []
{
    auto walks = walkOverCrossings(city().withFurniture);
    check(walks.numWalks > 10000);
    check(walks.numEntered == 0);
    check(walks.numBlocked < walks.numWalks / 1000);
};

// The free ground around a pole, in squares, before and after the pole is there.
struct Surroundings
{
    static constexpr auto numCells = 33;
    static constexpr auto spacing = 0.1;

    using Cells = std::array<std::array<int, numCells>, numCells>;

    explicit Surroundings(PlanVector poleToUse)
        : pole(poleToUse)
    {
        for (auto row = 0; row < numCells; ++row)
            for (auto column = 0; column < numCells; ++column)
                free[row][column] = isFree(city().withoutPoles, at(row, column));
    }

    PlanVector at(int row, int column) const
    {
        constexpr auto half = (numCells - 1) / 2;
        return {pole.x + (column - half) * spacing, pole.z + (row - half) * spacing};
    }

    struct Region
    {
        int numSquares = 0;
        bool reachesOut = false;
    };

    // Numbers the regions from 1 in `labels`.
    eacp::Vector<Region> regionsOf(const Cells& open, Cells& labels) const
    {
        auto regions = eacp::Vector<Region> {};
        labels = {};

        for (auto row = 0; row < numCells; ++row)
            for (auto column = 0; column < numCells; ++column)
                if (open[row][column] && !labels[row][column])
                    regions.add(fill(open, labels, row, column, regions.size() + 1));

        return regions;
    }

    static Region
        fill(const Cells& open, Cells& labels, int row, int column, int label)
    {
        struct Square
        {
            int row = 0;
            int column = 0;
        };

        auto region = Region {};
        auto waiting = eacp::Vector<Square> {{row, column}};
        labels[row][column] = label;

        for (auto index = 0; index < waiting.size(); ++index)
        {
            auto [atRow, atColumn] = waiting[index];
            ++region.numSquares;
            region.reachesOut |= atRow == 0 || atColumn == 0 || atRow == numCells - 1
                                 || atColumn == numCells - 1;

            for (auto nextRow = std::max(0, atRow - 1);
                 nextRow <= std::min(numCells - 1, atRow + 1);
                 ++nextRow)
                for (auto nextColumn = std::max(0, atColumn - 1);
                     nextColumn <= std::min(numCells - 1, atColumn + 1);
                     ++nextColumn)
                    if (open[nextRow][nextColumn] && !labels[nextRow][nextColumn])
                    {
                        labels[nextRow][nextColumn] = label;
                        waiting.add({nextRow, nextColumn});
                    }
        }

        return region;
    }

    // Free ground that the pole cuts off from the rest, leaving out slivers.
    struct Cut
    {
        // In m², of ground that is closed in on all sides.
        double largestPocket = 0.0;

        // Whether two parts remain that are only joined further away, if at all.
        bool splits = false;
    };

    Cut cut(double clearance) const
    {
        constexpr auto sliver = 4;

        auto open = free;

        for (auto row = 0; row < numCells; ++row)
            for (auto column = 0; column < numCells; ++column)
                if (posts().isWithin(at(row, column), clearance))
                    open[row][column] = 0;

        auto labelsBefore = Cells {};
        auto labelsAfter = Cells {};
        auto before = regionsOf(free, labelsBefore);
        auto after = regionsOf(open, labelsAfter);

        auto numPartsOf = eacp::Vector<int> {};
        numPartsOf.resize(before.size() + 1);
        auto counted = eacp::Vector<int> {};
        counted.resize(after.size() + 1);
        auto result = Cut {};

        for (auto row = 0; row < numCells; ++row)
            for (auto column = 0; column < numCells; ++column)
            {
                auto label = labelsAfter[row][column];

                if (label == 0 || counted[label])
                    continue;

                counted[label] = 1;
                auto& region = after[label - 1];
                auto labelBefore = labelsBefore[row][column];

                if (region.numSquares <= sliver)
                    continue;

                if (region.reachesOut)
                    result.splits |= ++numPartsOf[labelBefore] > 1;
                else if (before[labelBefore - 1].reachesOut)
                    result.largestPocket = std::max(
                        result.largestPocket, region.numSquares * spacing * spacing);
            }

        return result;
    }

    PlanVector pole;
    Cells free {};
};

auto tTraps = test("PolesInTheWay/noPoleClosesAPavementThatIsWideEnough") = []
{
    // The squares miss a gap that is only just wide enough.
    constexpr auto wideEnough = roomToPass + 2.0 * Surroundings::spacing;

    auto numNearSomething = 0;
    auto numClosedByAWideThing = 0;
    auto numSplits = 0;
    auto numPockets = 0;
    auto largestPocket = 0.0;
    auto widestClosedGap = 0.0;

    for (auto& pole: city().poles)
    {
        auto gap = gapBeside(pole);

        if (gap >= 1.4 && posts().near(pole, 1.4).size() == 1)
            continue;

        ++numNearSomething;

        if (gap < roomToPass)
            LOG("A gap of ", gap, " m at ", pole.x, ", ", pole.z);

        auto surroundings = Surroundings {pole};
        numClosedByAWideThing += surroundings.cut(1.0).splits;
        auto cut = surroundings.cut(CollisionWorld::postClearance);

        if (!cut.splits && cut.largestPocket == 0.0)
            continue;

        numSplits += cut.splits;
        numPockets += cut.largestPocket > 0.0;
        largestPocket = std::max(largestPocket, cut.largestPocket);
        widestClosedGap = std::max(widestClosedGap, gap);

        LOG(cut.splits ? "Closes the way at " : "Leaves a pocket at ",
            pole.x,
            ", ",
            pole.z,
            ": gap ",
            gap,
            " m, pocket ",
            cut.largestPocket,
            " m²");
    }

    LOG(numNearSomething,
        " poles stand near something; ",
        numSplits,
        " close the way beside them, ",
        numPockets,
        " leave a pocket, the largest of ",
        largestPocket,
        " m²; the widest closed gap is ",
        widestClosedGap,
        " m; something 1 m wider would close ",
        numClosedByAWideThing);
    check(numNearSomething > 100);
    check(numClosedByAWideThing > 0);
    check(widestClosedGap < wideEnough);
};

auto tWalks = test("SolidPosts/aWalkerGetsPastEveryPole") = []
{
    constexpr auto numDirections = 8;
    constexpr auto distance = 1.5;

    auto numWalks = 0;
    auto numHeldUp = 0;
    auto numHeldUpWithRoom = 0;
    auto numEntered = 0;

    for (auto& pole: city().poles)
        for (auto index = 0; index < numDirections; ++index)
        {
            auto axes = PlanAxes {2.0 * std::numbers::pi * index / numDirections};
            auto path =
                Path {moved(pole, axes.forward, -distance), axes, 2.0 * distance};

            if (!isFree(city().withPoles, path.start)
                || !isFree(city().withPoles, path.end()))
                continue;

            ++numWalks;
            auto outcome = walkAlong(city().withPoles, path);
            numEntered += outcome.enteredAPole;

            if (outcome.arrived || !walkAlong(city().withoutPoles, path).arrived)
                continue;

            ++numHeldUp;
            auto gap = gapBeside(pole);
            numHeldUpWithRoom += gap > roomToPass + 0.05;
            LOG("Held up at ",
                pole.x,
                ", ",
                pole.z,
                " in direction ",
                index,
                ": gap ",
                gap,
                " m");
        }

    LOG("Of ",
        numWalks,
        " walks straight at a pole ",
        numHeldUp,
        " were held up, ",
        numHeldUpWithRoom,
        " where there is room to pass");
    check(numWalks > 50000);
    check(numEntered == 0);
    check(numHeldUp < numWalks / 100);
};

auto tPlaces = test("SolidPosts/nobodyLandsGetsOutOrDrivesOffInAPole") = []
{
    auto numCars = 0;

    for (auto index = 0; index < city().poles.size(); index += 23)
    {
        auto& pole = city().poles[index];
        auto place = findStandingPlace(city().withPoles, pole.rounded());
        check(place.has_value());

        if (!place)
            continue;

        auto walker = PlanVector {place->position.x, place->position.z};
        check(!posts().isWithin(walker, 0.249));

        auto pose = city().streets.findPlaceForCar(city().withPoles, walker, 0.0);

        if (!pose)
            continue;

        ++numCars;
        auto car = Car {.x = pose->x, .z = pose->z, .yaw = pose->yaw};
        check(!posts().overlap(bodyOf(car)));

        auto wayOut = findWayOut(city().withPoles, car);
        check(wayOut
              && !posts().isWithin({wayOut->position.x, wayOut->position.z}, 0.249));
    }

    LOG(numCars, " cars appeared near poles");
    check(numCars > 300);
};

auto tDrives = test("SolidPosts/carsHitTheCitysPolesWithoutAJolt") = []
{
    constexpr auto numDirections = 8;
    constexpr auto runUp = 6.0;

    auto& world = city().withPoles;
    auto numHits = 0;
    auto numDrives = 0;

    for (auto pole = 0; pole < city().poles.size(); pole += 41)
        for (auto direction = 0; direction < numDirections; ++direction)
        {
            auto axes =
                PlanAxes {2.0 * std::numbers::pi * direction / numDirections};
            auto start = moved(city().poles[pole], axes.forward, -runUp);
            auto speed = std::array {3.0, 15.0, 24.0}[(pole + direction) % 3];
            auto car = Car {.x = start.x,
                            .z = start.z,
                            .yaw = std::atan2(axes.forward.x, -axes.forward.z),
                            .speed = speed};

            if (!canPlaceCar(world, car.pose()) || posts().overlap(bodyOf(car))
                || world.getParkedBodies().overlap(bodyOf(car)))
                continue;

            ++numDrives;
            auto hasHit = false;

            for (auto frame = 0; frame < 180; ++frame)
            {
                auto before = car;
                auto near = posts().near({car.x, car.z}, 6.0);
                near.addFrom(world.getParkedBodies().near({car.x, car.z}, 6.0));
                car.advance(
                    {.throttle = 0.3}, {}, world, std::span {near}, frameSeconds);

                auto distance = std::hypot(car.x - before.x, car.z - before.z);
                auto fastest = std::max(std::hypot(before.speed, before.slide),
                                        std::hypot(car.speed, car.slide));
                check(distance < (fastest + 0.5) * frameSeconds + 0.01);
                check(!posts().overlap(bodyOf(car)));
                hasHit |= car.lastHit && car.lastHit->bodyId >= Posts::firstId;
            }

            numHits += hasHit;
        }

    LOG(numHits, " of ", numDrives, " drives hit a pole");
    check(numHits > 200);
};

auto tDriver = test("SolidPosts/theDriverIsStoppedByOne") = []
{
    constexpr auto laneX = 4080.0;

    auto road = World::GroundLayer {};
    road.surface = (int) World::Surface::Asphalt;
    road.points = {{0.f, 0.f}, {160.f, 0.f}, {160.f, 160.f}, {0.f, 160.f}};
    road.triangleIndices = {0, 2, 1, 0, 3, 2};

    auto street = World::StreetSegment {};
    street.start = {(float) laneX, 155.f};
    street.end = {(float) laneX, 5.f};
    street.halfWidth = 3.f;
    street.direction = World::TravelDirection::StartToEnd;

    auto tile = World::Tile {};
    tile.key = {25, 0};
    tile.ground = {road};
    tile.streets = {street};

    for (auto x: {-1.2f, 0.f, 1.2f})
        tile.furniture.add({.kind = World::FurnitureKind::Signal,
                            .position = {(float) laneX + x, 40.f}});

    auto tiles = eacp::Vector<World::Tile> {tile};
    auto world = std::make_shared<CollisionWorld>(
        GroundLevels {tiles}, Footprints {tiles}, World::Terrain::embedded());
    world->setPosts(blendiny::City::solidPostsOf(tiles));

    auto camera = View::FlyingCamera {};
    camera.setPosition({(float) laneX + 5.f, 1.7f, 120.f});
    auto player = View::Player {camera};
    player.setWorld(world);
    player.walk();

    auto driver = View::Driver {};
    driver.setWorld(world, std::make_shared<const PickupStreets>(tiles));
    driver.update(player, {.getInOrOut = true});
    check(driver.isDriving());

    if (!driver.isDriving())
        return;

    for (auto frame = 0; frame < 900; ++frame)
    {
        driver.update(player, {.pedals = 1.0, .seconds = frameSeconds});
        check(!world->getPosts().overlap(bodyOf(*driver.getCar())));
    }

    check(driver.getCar()->lastHit.has_value());
    check(driver.getCar()->z > 40.0);
};

auto tCost = test("SolidPosts/lookingThemUpIsQuick") = []
{
    constexpr auto numLookups = 200000;
    auto numFound = 0;
    auto travelled = 0.0;

    auto perLookup = [&](auto&& lookup)
    {
        return 1e6 / numLookups
               * millisecondsOf(
                   [&]
                   {
                       for (auto index = 0; index < numLookups; ++index)
                       {
                           auto& pole =
                               city().poles[index * 7 % city().poles.size()];
                           lookup(PlanVector {pole.x + 0.5, pole.z + 0.2});
                       }
                   });
    };

    auto stepIn = [&](const CollisionWorld& world)
    {
        return perLookup(
            [&](PlanVector at)
            {
                auto floor = world.floorHeight(at.rounded());
                travelled += world.translate(at, {-0.03, 0.0}, floor).x - at.x;
            });
    };

    auto point =
        perLookup([&](PlanVector at) { numFound += posts().isWithin(at, 0.19); });
    auto near =
        perLookup([&](PlanVector at) { numFound += posts().near(at, 5.3).size(); });
    auto without = stepIn(city().withoutPoles);
    auto with = stepIn(city().withPoles);

    LOG("A point takes ",
        point,
        " ns, a car's surroundings ",
        near,
        " ns, and a walker's step ",
        with,
        " ns instead of ",
        without,
        " ns");
    check(numFound > numLookups && travelled < 0.0);
    check(point < 20000.0);
    check(near < 20000.0);
};
} // namespace SolidPostsTests
