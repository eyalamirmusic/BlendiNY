#include "Common.h"

#include <blendiny/Pedestrians/StepsAside.h>
#include <blendiny/World/Surface.h>

#include <eacp/Core/Utils/Logging.h>

#include <limits>

using namespace nano;
using namespace blendiny;
using namespace blendiny::Pedestrians;
using namespace PedestriansTests;

namespace StepsAsideTests
{
using eacp::LOG;
using World::PointXZ;

// East of the terrain's grid.
constexpr auto tileKey = World::TileKey {25, 0};
constexpr auto tileCorner = PointXZ {4000.f, 0.f};

// Where walkers of the first route go south and those of the second go north.
constexpr auto sharedLine = 50.f;
constexpr auto laneOffset = 0.388f;
constexpr auto sidewalkMiddle = PointXZ {tileCorner.x + sharedLine, 60.f};

struct Strip
{
    // From the tile's western edge.
    float west = 0.f;
    float east = 160.f;
};

World::GroundLayer sidewalkOn(Strip strip)
{
    return {.surface = (int) World::Surface::Flags,
            .points = {{strip.west, 0.f},
                       {strip.east, 0.f},
                       {strip.east, 160.f},
                       {strip.west, 160.f}},
            .triangleIndices = {0, 2, 1, 0, 3, 2}};
}

struct Street
{
    explicit Street(Strip strip = {},
                    const eacp::Vector<Movement::Post>& posts = {},
                    bool hasSecondRoute = true)
        : routes(tilesOf(strip, hasSecondRoute))
        , world(Movement::GroundLevels {tilesOf(strip, hasSecondRoute)},
                Movement::Footprints {{}},
                World::Terrain::embedded())
    {
        world.setPosts(Movement::Posts {posts});
    }

    static eacp::Vector<World::Tile> tilesOf(Strip strip, bool hasSecondRoute)
    {
        auto south = tileCorner.x + sharedLine - laneOffset;
        auto north = tileCorner.x + sharedLine + laneOffset;
        auto tile = World::Tile {};
        tile.key = tileKey;
        tile.ground = {sidewalkOn(strip)};
        tile.sidewalks = {{.route = 1,
                           .routeLength = 100.f,
                           .path = {{south, 10.f}, {south, 110.f}}}};

        if (hasSecondRoute)
            tile.sidewalks.add({.route = 2,
                                .routeLength = 100.f,
                                .path = {{north, 110.f}, {north, 10.f}}});

        return {tile};
    }

    SidewalkRoutes routes;
    Movement::CollisionWorld world;
};

constexpr auto secondsWatched = 120.0;

// `watch` gets the seconds and everyone within 40 m, in place.
template <typename Watch>
void watchStreet(const Street& street,
                 StepsAside::Viewer viewer,
                 double framesPerSecond,
                 Watch&& watch)
{
    auto stepsAside = StepsAside {street.routes, street.world};

    for (auto frame = 0; frame < (int) (secondsWatched * framesPerSecond); ++frame)
    {
        auto seconds = frame / framesPerSecond;
        auto people = eacp::Vector<PosedWalker> {};
        stepsAside.update(viewer, seconds);

        for (auto& walker: street.routes.walkersNear(viewer.position, 40.0, seconds))
            people.add(stepsAside.apply(walker));

        watch(seconds, people);
    }
}

double closestPair(const eacp::Vector<PosedWalker>& people)
{
    auto closest = std::numeric_limits<double>::max();

    for (auto a = 0; a < people.size(); ++a)
        for (auto b = a + 1; b < people.size(); ++b)
            closest = std::min(
                closest,
                distanceBetween(people[a].pose.position, people[b].pose.position));

    return closest;
}

auto tHeadOn = test("StepsAside/walkersWhoMeetHeadOnStayHalfAMetreApart") = []
{
    auto street = Street {};
    auto closest = std::numeric_limits<double>::max();
    auto closestOnLines = closest;

    watchStreet(street,
                {sidewalkMiddle},
                60.0,
                [&](double seconds, auto& people)
                {
                    closest = std::min(closest, closestPair(people));
                    closestOnLines = std::min(closestOnLines,
                                              closestPair(street.routes.walkersNear(
                                                  sidewalkMiddle, 40.0, seconds)));
                });

    LOG("They pass ", closest, " m apart, ", closestOnLines, " m on their lines");
    check(closestOnLines < 0.1);
    check(closest > 0.5);
};

auto tPlayer = test("StepsAside/nobodyTouchesAStandingPlayer") = []
{
    // Alone, and with others who step aside too.
    for (auto hasSecondRoute: {false, true})
    {
        auto street = Street {{}, {}, hasSecondRoute};
        auto closest = std::numeric_limits<double>::max();

        watchStreet(street,
                    {sidewalkMiddle, true},
                    60.0,
                    [&](double, auto& people)
                    {
                        for (auto& walker: people)
                            closest = std::min(closest,
                                               distanceBetween(walker.pose.position,
                                                               sidewalkMiddle));
                    });

        LOG("The player stands ", closest, " m from the nearest walker");
        check(closest > 0.5);
    }
};

auto tFlying = test("StepsAside/nobodyStepsRoundAViewerWhoFlies") = []
{
    auto street = Street {{}, {}, false};

    watchStreet(
        street,
        {sidewalkMiddle, false},
        15.0,
        [&](double seconds, auto& people)
        {
            auto onLines = street.routes.walkersNear(sidewalkMiddle, 40.0, seconds);

            for (auto index = 0; index < people.size(); ++index)
                check(people[index].pose.position == onLines[index].pose.position);
        });
};

auto tReturn = test("StepsAside/everyoneComesBackToTheLine") = []
{
    constexpr auto secondsToReturn = 4.0;
    auto street = Street {};
    auto lastNear = std::map<RouteWalker, double> {};
    auto numChecked = 0;
    auto furthest = 0.0;

    auto watch = [&](double seconds, auto& people)
    {
        for (auto& walker: people)
        {
            auto line = street.routes.poseAt(walker.walker, seconds);
            auto aside = distanceBetween(line->position, walker.pose.position);
            furthest = std::max(furthest, aside);

            for (auto& other: people)
                if (other.walker != walker.walker
                    && distanceBetween(other.pose.position, walker.pose.position)
                           < 7.0)
                    lastNear[walker.walker] = seconds;

            // Further away, some may still come back from people out of sight.
            if (seconds - lastNear[walker.walker] > secondsToReturn
                && distanceBetween(walker.pose.position, sidewalkMiddle) < 20.0)
            {
                ++numChecked;
                check(aside == 0.0);
            }
        }
    };

    watchStreet(street, {sidewalkMiddle}, 30.0, watch);
    LOG("Up to ", furthest, " m aside, back in place ", numChecked, " times");
    check(numChecked > 100);
    check(furthest > 0.25);
    check(furthest < 0.9);
};

auto tRates = test("StepsAside/doNotDependOnTheFrameRate") = []
{
    auto street = Street {};

    auto placesAt = [&](double framesPerSecond)
    {
        auto places = std::map<std::pair<int, RouteWalker>, PointXZ> {};
        auto watch = [&](double seconds, auto& people)
        {
            if (seconds == std::floor(seconds))
                for (auto& walker: people)
                    places[{(int) seconds, walker.walker}] = walker.pose.position;
        };
        watchStreet(street, {sidewalkMiddle, true}, framesPerSecond, watch);
        return places;
    };

    auto expected = placesAt(60.0);
    check(expected.size() > 500);

    for (auto framesPerSecond: {7.0, 15.0, 50.0, 60.0})
    {
        auto places = placesAt(framesPerSecond);
        check(places.size() == expected.size());

        for (auto& [when, place]: places)
            check(distanceBetween(place, expected[when]) < 0.001);
    }
};

auto tNarrow = test("StepsAside/nobodyLeavesANarrowSidewalk") = []
{
    constexpr auto strip = Strip {sharedLine - 0.5f, sharedLine + 0.35f};
    auto street = Street {strip};
    auto furthestEast = 0.f;
    auto furthestWest = 1000.f;

    watchStreet(street,
                {sidewalkMiddle, true},
                60.0,
                [&](double seconds, auto& people)
                {
                    for (auto& walker: people)
                    {
                        auto line = street.routes.poseAt(walker.walker, seconds);
                        auto isAside = line->position != walker.pose.position;
                        auto east = walker.pose.position.x - tileCorner.x;

                        if (!isAside)
                            continue;

                        furthestEast = std::max(furthestEast, east);
                        furthestWest = std::min(furthestWest, east);
                    }
                });

    LOG("On a strip 0.85 m wide they use ", furthestEast - furthestWest, " m");
    check(furthestEast > sharedLine + 0.1f);
    check(furthestEast < strip.east - 0.15f);
    check(furthestWest > strip.west + 0.15f);
};

auto tPosts = test("StepsAside/nobodyStepsIntoAPost") = []
{
    constexpr auto radius = 0.1;
    auto posts = eacp::Vector<Movement::Post> {};

    for (auto z = 20.0; z < 100.0; z += 7.0)
        for (auto side: {-0.4, 0.4})
            posts.add({.position = {sidewalkMiddle.x + side, z}, .radius = radius});

    auto street = Street {{}, posts};
    auto numAside = 0;

    watchStreet(street,
                {sidewalkMiddle},
                60.0,
                [&](double seconds, auto& people)
                {
                    for (auto& walker: people)
                    {
                        auto [x, z] = walker.pose.position;
                        auto line = street.routes.poseAt(walker.walker, seconds);

                        if (line->position == walker.pose.position)
                            continue;

                        ++numAside;
                        check(!street.world.getPosts().isWithin({x, z}, 0.24));
                    }
                });

    check(numAside > 100);
};

auto tSmooth = test("StepsAside/nobodyJumpsSideways") = []
{
    constexpr auto framesPerSecond = 60.0;
    auto street = Street {};
    auto before = std::map<RouteWalker, PointXZ> {};
    auto fastest = 0.0;

    watchStreet(street,
                {sidewalkMiddle, true},
                framesPerSecond,
                [&](double, auto& people)
                {
                    auto now = std::map<RouteWalker, PointXZ> {};

                    for (auto& walker: people)
                    {
                        now[walker.walker] = walker.pose.position;

                        if (before.contains(walker.walker))
                            fastest = std::max(fastest,
                                               distanceBetween(before[walker.walker],
                                                               walker.pose.position)
                                                   * framesPerSecond);
                    }

                    before = now;
                });

    LOG("The fastest one moves at ", fastest, " m/s");
    check(fastest < 2.0);
};
} // namespace StepsAsideTests
