#include "Common.h"

#include <blendiny/Pedestrians/PersonPose.h>
#include <blendiny/Pedestrians/SohoLoops.h>
#include <blendiny/Pedestrians/StepsAside.h>
#include <blendiny/World/Surface.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>

using namespace nano;

namespace CitySidestepsTests
{
using namespace blendiny;
using namespace blendiny::Pedestrians;
using eacp::LOG;
using World::PointXZ;

constexpr auto midtown = PointXZ {-700.f, -3900.f};
constexpr auto timesSquare = PointXZ {-983.f, -3974.f};
constexpr auto sohoStart = PointXZ {-0.15f, -73.2f};
constexpr auto secondsWatched = 120.0;
constexpr auto framesPerSecond = 30.0;
constexpr auto radius = 44.0;

double metresBetween(PointXZ a, PointXZ b)
{
    return std::hypot((double) a.x - b.x, (double) a.z - b.z);
}

// In someone's way.
PointXZ onALineNear(PointXZ place)
{
    constexpr auto secondsOfPassing = 30.0;
    auto walkers =
        city()->getSidewalks().walkersNear(place, radius, secondsOfPassing);
    auto nearest = std::ranges::min_element(
        walkers,
        {},
        [&](auto& walker) { return metresBetween(walker.pose.position, place); });
    return nearest->pose.position;
}

// Where SoHo's two loops of a block come closest.
PointXZ narrowPlace()
{
    auto& routes = city()->getSidewalks();
    auto closest = 1000.0;
    auto place = PointXZ {};

    for (auto inner = *routes.find(firstSohoLoopId);
         inner + 1 < routes.getRoutes().size();
         inner += 2)
        for (auto& leg: routes[inner].legs)
            for (auto& other: routes[inner + 1].legs)
                if (auto metres = metresBetween(leg.start, other.start);
                    metres < closest)
                {
                    closest = metres;
                    place = leg.start;
                }

    return place;
}

class FeetWatcher
{
public:
    // Call in every frame, for each foot. Returns how far one on the ground is from
    // where it was put down.
    std::optional<double> slideOf(const PosedWalker& walker, bool isLeft)
    {
        constexpr auto lastPlanted = 0.42f;
        auto person = city()->getSidewalks().appearanceOf(walker, 0.f);
        auto shape = PersonShape::from(person.id);
        auto pose = PersonPose::of(shape, WalkState::of(person));

        auto& print = prints[{walker.walker, isLeft}];
        auto phase = std::fmod(person.gait + (isLeft ? 0.5f : 0.f), 1.f);

        if (phase > lastPlanted)
        {
            print.reset();
            return {};
        }

        auto bone = isLeft ? Bone::LeftShoe : Bone::RightShoe;
        auto ankle =
            eacp::Maths::transformPoint(pose[bone], restPivotOf(bone, shape.outfit));
        auto sine = std::sin(person.heading);
        auto cosine = std::cos(person.heading);
        auto foot = PointXZ {person.position.x + cosine * ankle.x + sine * ankle.z,
                             person.position.z - sine * ankle.x + cosine * ankle.z};

        if (!print)
            print = foot;

        return metresBetween(*print, foot);
    }

private:
    std::map<std::pair<RouteWalker, bool>, std::optional<PointXZ>> prints;
};

// Looks for people who sway from side to side or stop walking forwards.
class GaitWatcher
{
public:
    // Call in every frame. Both are the same walker.
    void watch(const PosedWalker& line, const PosedWalker& walker, double seconds)
    {
        auto sine = std::sin(line.pose.heading);
        auto cosine = std::cos(line.pose.heading);
        auto place = walker.pose.position;
        auto side = (place.x - line.pose.position.x) * cosine
                    - (place.z - line.pose.position.z) * sine;
        auto& track = tracks[line.walker];

        if (seconds - track.seconds < 1.5 / framesPerSecond)
        {
            auto sideways = (side - track.side) * framesPerSecond;
            auto forward = (sine * (place.x - track.place.x)
                            + cosine * (place.z - track.place.z))
                           * framesPerSecond;
            numStopped += side != 0.0 && line.pose.pace > 0.6 && forward < 0.2;
            countTurns(track, sideways, seconds);
        }

        track.seconds = seconds;
        track.side = side;
        track.place = place;
    }

    int numQuickTurns = 0;
    int numStopped = 0;

private:
    struct Track
    {
        double seconds = -1.0;
        double side = 0.0;
        PointXZ place;
        double direction = 0.0;
        double lastMoved = 0.0;
    };

    void countTurns(Track& track, double sideways, double seconds)
    {
        constexpr auto visibleSpeed = 0.1;
        constexpr auto quickTurnSeconds = 0.3;

        if (std::abs(sideways) < visibleSpeed)
            return;

        auto direction = std::copysign(1.0, sideways);
        numQuickTurns += direction == -track.direction
                         && seconds - track.lastMoved < quickTurnSeconds;
        track.direction = direction;
        track.lastMoved = seconds;
    }

    std::map<RouteWalker, Track> tracks;
};

struct Findings
{
    int numAside = 0;
    int numWatched = 0;
    int numQuickTurns = 0;
    int numStopped = 0;
    int numOffPavement = 0;
    int numInBuildings = 0;
    int numNearWalls = 0;
    int numNearPosts = 0;
    int numPairsUnderHalfAMetre = 0;
    int numPairsUnderHalfAMetreOnLines = 0;
    double closestPair = 1000.0;
    double furthestAside = 0.0;
    double fastestSideways = 0.0;
    double closestPairOnLines = 1000.0;
    double closestToPlayer = 1000.0;

    // Feet slide where the lines bend, too.
    double largestSlideOnLines = 0.0;
    double largestExtraSlide = 0.0;
};

std::optional<int> surfaceAt(PointXZ point)
{
    auto ground = city()->getWorld().getGround().levelAt(point);
    return ground ? std::optional {ground->surface} : std::nullopt;
}

void watchPlace(Findings& found, const PosedWalker& line, PointXZ place)
{
    auto& world = city()->getWorld();
    auto middle = Movement::PlanVector {place.x, place.z};

    ++found.numAside;
    found.numOffPavement += surfaceAt(place) != surfaceAt(line.pose.position);
    found.numInBuildings += world.isInsideBuilding(place);
    found.numNearWalls += world.isNearBuilding(middle, 0.23);
    found.numNearPosts += world.getPosts().isWithin(middle, 0.24);
}

int pairsUnderHalfAMetre(const eacp::Vector<PosedWalker>& people, double& closest)
{
    auto numPairs = 0;

    for (auto a = 0; a < people.size(); ++a)
        for (auto b = a + 1; b < people.size(); ++b)
        {
            auto metres =
                metresBetween(people[a].pose.position, people[b].pose.position);
            closest = std::min(closest, metres);
            numPairs += metres < 0.5;
        }

    return numPairs;
}

Findings watch(PointXZ place, bool isOnFoot)
{
    auto& routes = city()->getSidewalks();
    auto stepsAside = StepsAside {routes, city()->getWorld()};
    auto feet = FeetWatcher {};
    auto feetOnLines = FeetWatcher {};
    auto gaits = GaitWatcher {};
    auto found = Findings {};
    auto sides = std::map<RouteWalker, double> {};

    for (auto frame = 0; frame < (int) (secondsWatched * framesPerSecond); ++frame)
    {
        auto seconds = frame / framesPerSecond;
        stepsAside.update({place, isOnFoot}, seconds);
        auto lines = routes.walkersNear(place, radius, seconds);
        auto people = eacp::Vector<PosedWalker> {};
        auto sidesBefore = std::exchange(sides, {});

        for (auto& line: lines)
        {
            auto walker = people.add(stepsAside.apply(line));
            auto aside = metresBetween(line.pose.position, walker.pose.position);
            sides[line.walker] = aside;
            gaits.watch(line, walker, seconds);
            ++found.numWatched;

            if (auto before = sidesBefore.find(line.walker);
                before != sidesBefore.end())
                found.fastestSideways =
                    std::max(found.fastestSideways,
                             std::abs(aside - before->second) * framesPerSecond);

            found.furthestAside = std::max(found.furthestAside, aside);

            for (auto isLeft: {false, true})
            {
                auto onLine = feetOnLines.slideOf(line, isLeft);
                auto inPlace = feet.slideOf(walker, isLeft);

                if (!onLine || !inPlace)
                    continue;

                found.largestSlideOnLines =
                    std::max(found.largestSlideOnLines, *onLine);
                found.largestExtraSlide =
                    std::max(found.largestExtraSlide, *inPlace - *onLine);
            }

            if (isOnFoot)
                found.closestToPlayer =
                    std::min(found.closestToPlayer,
                             metresBetween(walker.pose.position, place));

            if (aside > 0.0)
                watchPlace(found, line, walker.pose.position);
        }

        found.numPairsUnderHalfAMetre +=
            pairsUnderHalfAMetre(people, found.closestPair);
        found.numPairsUnderHalfAMetreOnLines +=
            pairsUnderHalfAMetre(lines, found.closestPairOnLines);
    }

    found.numQuickTurns = gaits.numQuickTurns;
    found.numStopped = gaits.numStopped;
    return found;
}

Findings checkPlace(const char* name, PointXZ place, bool isOnFoot)
{
    auto found = watch(place, isOnFoot);

    LOG(name,
        " at ",
        place.x,
        ", ",
        place.z,
        ": ",
        found.numAside,
        " times aside, by up to ",
        found.furthestAside,
        " m and ",
        found.fastestSideways,
        " m/s; ",
        found.numPairsUnderHalfAMetre,
        " pairs under 0.5 m, ",
        found.numPairsUnderHalfAMetreOnLines,
        " on their lines, the closest ",
        found.closestPair,
        " m, ",
        found.closestPairOnLines,
        " m on their lines; feet slide ",
        found.largestSlideOnLines,
        " m on their lines and ",
        found.largestExtraSlide,
        " m more in a sidestep");
    LOG("  off the pavement ",
        found.numOffPavement,
        ", in buildings ",
        found.numInBuildings,
        ", near walls ",
        found.numNearWalls,
        ", near posts ",
        found.numNearPosts,
        "; the player stands ",
        found.closestToPlayer,
        " m from the nearest walker");
    LOG("  in ",
        found.numWatched / framesPerSecond / 60.0,
        " minutes of walking, ",
        found.numQuickTurns,
        " quick turns from side to side and ",
        found.numStopped,
        " frames without a step forwards");

    check(found.numAside > 0 || !isOnFoot);
    check(found.numOffPavement == 0);
    check(found.numInBuildings == 0);
    check(found.numNearWalls == 0);
    check(found.numNearPosts == 0);
    check(found.numPairsUnderHalfAMetre <= found.numPairsUnderHalfAMetreOnLines);
    check(found.fastestSideways < 0.8);
    check(found.largestExtraSlide < 0.07);
    return found;
}

auto tMidtown = test("CitySidesteps/keepToMidtownsSidewalks") = []
{
    checkPlace("Midtown", midtown, false);

    auto onFoot = checkPlace("Midtown on foot", onALineNear(midtown), true);
    check(onFoot.closestToPlayer > 0.5);
};

auto tTimesSquare = test("CitySidesteps/keepToTimesSquaresSidewalks") = []
{
    auto onFoot = checkPlace("Times Square on foot", onALineNear(timesSquare), true);
    check(onFoot.closestToPlayer > 0.5);
};

auto tSohoStart = test("CitySidesteps/keepToTheSidewalksWhereTheWalkStarts") = []
{ checkPlace("SoHo on foot", onALineNear(sohoStart), true); };

auto tNarrowSoho = test("CitySidesteps/keepToSohosNarrowSidewalk") = []
{
    checkPlace("SoHo's narrow side", narrowPlace(), false);
    checkPlace("SoHo's narrow side on foot", narrowPlace(), true);
};
} // namespace CitySidestepsTests
