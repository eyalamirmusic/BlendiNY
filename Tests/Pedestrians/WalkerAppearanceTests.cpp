#include "Common.h"

#include <blendiny/Pedestrians/PersonPose.h>
#include <blendiny/World/Angles.h>

#include <eacp/Core/Utils/Logging.h>

#include <optional>

using namespace nano;
using namespace blendiny::Pedestrians;
using namespace PedestriansTests;
using blendiny::World::PointXZ;

namespace WalkerAppearanceTests
{
constexpr auto routeLength = 300.f;

SidewalkRoutes straightRoutes()
{
    auto tile = blendiny::World::Tile {};

    for (auto route = 0; route < 40; ++route)
        tile.sidewalks.add({.route = route,
                            .routeLength = routeLength,
                            .path = {{0.f, 0.f}, {routeLength, 0.f}}});

    return SidewalkRoutes {eacp::Vector<blendiny::World::Tile> {tile}};
}

PedestrianAppearance
    appearanceAt(const SidewalkRoutes& routes, RouteWalker walker, double seconds)
{
    return routes.appearanceOf({walker, *routes.poseAt(walker, seconds)}, 0.f);
}

struct Foot
{
    // From 0, where the heel lands, to below 1.
    float phase = 0.f;

    PointXZ ankle;
};

Foot footOf(const PersonShape& shape, const PedestrianAppearance& person, Bone shoe)
{
    const auto pose = PersonPose::of(shape, WalkState::of(person));
    const auto ankle =
        eacp::Maths::transformPoint(pose[shoe], restPivotOf(shoe, shape.outfit));
    const auto left = blendiny::World::localXAxis(person.heading);
    const auto forward = blendiny::World::localZAxis(person.heading);
    const auto isLeft = shoe == Bone::LeftShoe;

    return {std::fmod(person.gait + (isLeft ? 0.5f : 0.f), 1.f),
            {person.position.x + left.x * ankle.x + forward.x * ankle.z,
             person.position.z + left.z * ankle.x + forward.z * ankle.z}};
}

struct Slide
{
    void include(Slide other)
    {
        along = std::max(along, other.along);
        across = std::max(across, other.across);
    }

    // Metres along the route, which follows the x axis, and across it.
    double along = 0.0;
    double across = 0.0;
};

Slide largestSlideOf(const SidewalkRoutes& routes, RouteWalker walker, Bone shoe)
{
    constexpr auto lastPlantedPhase = 0.42f;
    constexpr auto step = 0.01;
    constexpr auto lengthOfTurn = 2.0;

    const auto shape = PersonShape::from(routes.identityOf(walker).id);
    auto planted = std::optional<Foot> {};
    auto largest = Slide {};

    for (auto time = 0.0; time < 30.0; time += step)
    {
        const auto distance = routes.poseAt(walker, time)->distance;
        const auto foot = footOf(shape, appearanceAt(routes, walker, time), shoe);
        const auto isTurning = distance < lengthOfTurn
                               || distance > (double) routeLength - lengthOfTurn;

        if (isTurning || foot.phase > lastPlantedPhase)
            planted.reset();
        else if (!planted)
            planted = foot;
        else
            largest.include({std::abs((double) foot.ankle.x - planted->ankle.x),
                             std::abs((double) foot.ankle.z - planted->ankle.z)});
    }

    return largest;
}

auto tSlide = test("WalkerAppearance/plantedFeetStayInPlace") = []
{
    const auto routes = straightRoutes();
    auto largest = Slide {};

    for (auto route = 0; route < routes.getRoutes().size(); ++route)
        for (auto walker = 0; walker < 3; ++walker)
            for (auto shoe: {Bone::RightShoe, Bone::LeftShoe})
                largest.include(largestSlideOf(routes, {route, walker}, shoe));

    eacp::LOG("A planted foot slides at most ",
              largest.along * 1000.0,
              " mm along the route and ",
              largest.across * 1000.0,
              " mm across it");

    check(largest.along < 0.005);

    // The lane sways sideways by up to 16 mm in a second, and the feet with it.
    check(largest.across < 0.01);
};

auto tStart = test("WalkerAppearance/theGaitStartsAtTheWalkersOwnPhase") = []
{
    const auto shape = PersonShape::from(1608645733u);
    check(isNear(shape.gaitAfter(0.0), 0.18535, 1e-5));
    check(isNear(shape.gaitAfter(shape.stride * 3.0), 0.18535, 1e-5));
    check(isNear(shape.gaitAfter(shape.stride * 0.5), 0.68535, 1e-5));
    check(isNear(shape.gaitAfter(shape.stride * -0.5), 0.68535, 1e-5));
};

auto tGaitRange = test("WalkerAppearance/theGaitStaysBelowOne") = []
{
    auto shape = PersonShape {};
    shape.startGait = 0.f;
    check(shape.gaitAfter(-1e-12) == 0.f);
    check(shape.gaitAfter(1e7) < 1.f);
};

auto tComplete = test("WalkerAppearance/hasAllThatDrawingNeeds") = []
{
    constexpr auto seconds = 45.335;
    const auto& routes = cityRoutes();
    const auto walker = RouteWalker {*routes.find(176), 0};
    const auto pose = *routes.poseAt(walker, seconds);
    const auto person = routes.appearanceOf({walker, pose}, 12.5f);

    check(person.id == 1608645733u);
    check(person.position == pose.position);
    check(person.height == 12.5f);
    check(isNear(person.heading, pose.heading, 1e-6));
    check(isNear(person.pace, 1.390376, 1e-6));
    check(person.opacity == 1.f);
    check(!person.isWaiting);
    check(person.gait == PersonShape::from(person.id).gaitAfter(pose.metresWalked));
};
} // namespace WalkerAppearanceTests
