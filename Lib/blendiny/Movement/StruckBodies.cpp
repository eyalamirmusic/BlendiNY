#include "StruckBodies.h"
#include "CollisionWorld.h"
#include "PlanAxes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace blendiny::Movement
{
namespace
{
constexpr auto leastKnock = 0.3;
constexpr auto secondsOfOneHit = 0.36;
constexpr auto muchHarder = 1.2;

constexpr auto secondsOfSliding = 1.02;
constexpr auto fastestStruckSpin = 2.86;
constexpr auto leastClosingSpeed = 0.002;

constexpr auto fastestWaitingSpeed = 0.06;

// Far enough for the one that a struck body hits to hit another in the same frame.
constexpr auto neighbourReach = 25.0;

constexpr auto parkedGap = 0.00008;

double changedBy(double value, double target, double maxChange)
{
    return value + std::clamp(target - value, -maxChange, maxChange);
}

double angleBetween(double from, double to)
{
    return std::remainder(to - from, 2.0 * std::numbers::pi);
}

// Speeds along and across a body or a lane.
struct AxisSpeeds
{
    AxisSpeeds(PlanVector velocity, const PlanAxes& axesToUse)
        : axes(axesToUse)
        , along(axes.alongOf(velocity))
        , across(axes.acrossOf(velocity))
    {
    }

    PlanVector velocity() const
    {
        return {axes.forward.x * along + axes.right.x * across,
                axes.forward.z * along + axes.right.z * across};
    }

    PlanAxes axes;
    double along;
    double across;
};

bool isMoving(const Body& body)
{
    return body.velocity.x != 0.0 || body.velocity.z != 0.0 || body.spin != 0.0;
}

double knockOf(const Body& before, const Body& after)
{
    auto speed = std::hypot(after.velocity.x - before.velocity.x,
                            after.velocity.z - before.velocity.z);
    auto atTheEnds = std::abs(after.spin - before.spin) * after.halfLength;
    return std::max(speed, atTheEnds);
}

void noteHit(StruckBody& struck, double strength)
{
    auto isNew = strength >= leastKnock
                 && (struck.secondsSinceHit >= secondsOfOneHit
                     || strength > struck.hitStrength + muchHarder);

    if (!isNew)
        return;

    struck.secondsSinceHit = 0.0;
    struck.hitStrength = strength;
}

void slide(StruckBody& struck, double seconds)
{
    constexpr auto lightestTruck = 2800.0;
    constexpr auto secondsBeforeBraking = 0.16;

    auto& body = struck.body;
    auto isHeavy = body.mass > lightestTruck;
    auto driversBraking = isHeavy ? 4.03 : 5.1;
    auto braking =
        struck.secondsSinceHit < secondsBeforeBraking ? 0.62 : driversBraking;

    if (body.isParked)
        braking = 6.92;

    auto sidewaysGrip = isHeavy ? 6.25 : 7.42;

    auto speeds = AxisSpeeds {body.velocity, PlanAxes {body.pose.yaw}};
    speeds.along = changedBy(speeds.along, 0.0, braking * seconds);
    speeds.across = changedBy(speeds.across, 0.0, sidewaysGrip * seconds);
    body.velocity = speeds.velocity();

    auto spinLoss = 1.24 + 1.42 * std::abs(body.spin);
    body.spin = changedBy(body.spin, 0.0, spinLoss * seconds);
}

// Aims ahead on the lane, so that the wheels lead the way back.
void steerToLane(Body& body, const LaneTarget& lane, double seconds)
{
    constexpr auto tooFarTurned = 1.07;
    constexpr auto besideLane = 0.7;
    constexpr auto speedBesideLane = 3.6;

    auto axes = PlanAxes {lane.pose.yaw};
    auto turn = angleBetween(body.pose.yaw, lane.pose.yaw);
    auto offset =
        axes.acrossOf({lane.pose.x - body.pose.x, lane.pose.z - body.pose.z});

    auto wanted = lane.wantedSpeed;

    if (std::abs(turn) > tooFarTurned)
        wanted = 0.0;
    else if (std::abs(offset) > besideLane)
        wanted = std::min(wanted, speedBesideLane);

    auto speeds = AxisSpeeds {body.velocity, axes};
    auto wantedAcross = std::clamp(2.9 * offset, -1.86, 1.86);
    speeds.across = changedBy(speeds.across, wantedAcross, 7.25 * seconds);
    speeds.along = changedBy(
        speeds.along, wanted, (wanted > speeds.along ? 2.56 : 6.15) * seconds);
    body.velocity = speeds.velocity();

    auto aim = turn + std::atan2(speeds.across, std::max(3.6, speeds.along));
    auto wantedSpin = std::clamp(5.31 * aim, -1.38, 1.38);
    body.spin = changedBy(body.spin, wantedSpin, 7.0 * seconds);
}

void roll(StruckBody& struck, double seconds)
{
    constexpr auto fastestSpinToSteer = 0.45;

    auto& body = struck.body;
    struck.secondsSinceHit += seconds;

    auto canSteer = struck.lane && struck.lane->wantedSpeed > fastestWaitingSpeed
                    && struck.secondsSinceHit > secondsOfSliding
                    && std::abs(body.spin) < fastestSpinToSteer;

    if (canSteer)
        steerToLane(body, *struck.lane, seconds);
    else
        slide(struck, seconds);

    body.pose.x += body.velocity.x * seconds;
    body.pose.z += body.velocity.z * seconds;
    body.pose.yaw += body.spin * seconds;
}

bool areNear(const Body& a, const Body& b, double distance)
{
    auto x = a.pose.x - b.pose.x;
    auto z = a.pose.z - b.pose.z;
    auto reach = distance + a.halfLength + a.halfWidth + b.halfLength + b.halfWidth;

    return x * x + z * z < reach * reach;
}

std::optional<BodyContact> touching(const Body& body, const Body& other)
{
    return areNear(body, other, 0.0) ? contactBetween(body, other) : std::nullopt;
}

void move(Body& body, PlanVector direction, double distance)
{
    body.pose.x += distance * direction.x;
    body.pose.z += distance * direction.z;
}

Body wallLike(Body body)
{
    body.mass = Body::unmovable;
    body.yawInertia = Body::unmovable;
    return body;
}

void applyImpulse(Body& body, Body& other, const BodyContact& contact)
{
    auto closing = closingSpeed(body, other, contact);

    if (closing <= leastClosingSpeed)
        return;

    auto bounce = std::min(0.16, 0.019 * closing);
    auto impulse = contactImpulse(body, other, contact, bounce);

    for (auto [pushed, sign]: {std::pair {&body, 1.0}, std::pair {&other, -1.0}})
    {
        if (pushed->mass == Body::unmovable)
            continue;

        pushed->push({sign * impulse.x, sign * impulse.z}, contact.point);
        pushed->spin =
            std::clamp(pushed->spin, -fastestStruckSpin, fastestStruckSpin);
    }
}

// Leaves `other` alone unless the hit knocks it away, and says whether it did.
bool knock(Body& body, Body& other, const BodyContact& contact)
{
    auto pushedBody = body;
    auto pushedOther = other;
    applyImpulse(pushedBody, pushedOther, contact);

    if (other.keepsLane || isKnockedAway(other, pushedOther))
    {
        body = pushedBody;
        other = pushedOther;
        return true;
    }

    auto wall = wallLike(other);
    applyImpulse(body, wall, contact);
    return false;
}

struct GroundCheck
{
    bool canCross(PlanVector from, PlanVector to) const
    {
        auto start = from.rounded();
        auto end = to.rounded();

        return world.isRoad(end)
               || (!world.isRoad(start)
                   && (world.canDrive(end) || !world.canDrive(start)));
    }

    template <std::size_t size>
    bool canCrossAll(const std::array<PlanVector, size>& from,
                     const std::array<PlanVector, size>& to) const
    {
        for (auto index = std::size_t {0}; index < size; ++index)
            if (!canCross(from[index], to[index]))
                return false;

        return true;
    }

    // Unit length, towards ground that can be driven on.
    PlanVector normalAt(PlanVector from, PlanVector to) const
    {
        constexpr auto probe = 0.24;

        auto freeAt = [&](double x, double z)
        { return (double) canCross(from, {to.x + x, to.z + z}); };

        auto normal = PlanVector {freeAt(probe, 0.0) - freeAt(-probe, 0.0),
                                  freeAt(0.0, probe) - freeAt(0.0, -probe)};

        if (normal.x == 0.0 && normal.z == 0.0)
            normal = {from.x - to.x, from.z - to.z};

        auto length = std::hypot(normal.x, normal.z);
        return length > 0.0 ? PlanVector {normal.x / length, normal.z / length}
                            : PlanVector {};
    }

    const CollisionWorld& world;
};

std::array<PlanVector, 5> wheelsAndMiddle(const Body& body, const CarPose& pose)
{
    constexpr auto wheelAlong = 0.672;
    constexpr auto wheelAcross = 0.778;

    auto axes = PlanAxes {pose.yaw};
    auto along = wheelAlong * body.halfLength;
    auto across = wheelAcross * body.halfWidth;

    auto at = [&](double forward, double right)
    {
        return PlanVector {pose.x + forward * axes.forward.x + right * axes.right.x,
                           pose.z + forward * axes.forward.z + right * axes.right.z};
    };

    return {at(along, across),
            at(along, -across),
            at(-along, across),
            at(-along, -across),
            at(0.0, 0.0)};
}

// Keeps wheels that were on the road off the kerb, and the others out of buildings.
bool stayOnGround(Body& body, const CarPose& before, const CollisionWorld& world)
{
    auto ground = GroundCheck {world};
    auto starts = wheelsAndMiddle(body, before);
    auto ends = wheelsAndMiddle(body, body.pose);

    for (auto index = std::size_t {0}; index < ends.size(); ++index)
    {
        if (ground.canCross(starts[index], ends[index]))
            continue;

        auto normal = ground.normalAt(starts[index], ends[index]);
        auto entering = std::max(
            0.0, -(body.velocity.x * normal.x + body.velocity.z * normal.z));
        auto lever = (ends[index].x - body.pose.x) * normal.z
                     - (ends[index].z - body.pose.z) * normal.x;

        body.velocity.x += 1.065 * entering * normal.x;
        body.velocity.z += 1.065 * entering * normal.z;
        body.spin =
            std::clamp(0.33 * body.spin + 0.034 * lever * entering, -1.49, 1.49);

        auto entered = (before.x - body.pose.x) * normal.x
                       + (before.z - body.pose.z) * normal.z;
        body.pose.yaw = before.yaw;
        move(body, normal, std::max(0.0, entered));

        auto end = wheelsAndMiddle(body, body.pose)[index];

        if (!ground.canCross(starts[index], end))
        {
            // The normal is rough, so a step along a slanting kerb can still enter it.
            auto alongKerb =
                std::hypot(body.pose.x - before.x, body.pose.z - before.z);
            move(body, normal, alongKerb);

            if (!ground.canCrossAll(starts, wheelsAndMiddle(body, body.pose)))
                body.pose = before;
        }

        return true;
    }

    return false;
}

bool stayOutOf(Body& body, const Body& playerCar)
{
    auto contact = touching(body, playerCar);

    if (!contact)
        return false;

    auto& normal = contact->normal;
    auto entering =
        std::max(0.0, -(body.velocity.x * normal.x + body.velocity.z * normal.z));
    body.velocity.x += entering * normal.x;
    body.velocity.z += entering * normal.z;
    body.spin *= 0.42;
    move(body, normal, contact->depth + parkedGap);
    return true;
}
} // namespace

struct StruckBodies::Scene
{
    bool isLaneFree(const StruckBody& returning) const
    {
        auto& lane = returning.lane->pose;
        auto axes = PlanAxes {lane.yaw};
        auto inLane = returning.body;
        auto offset =
            axes.acrossOf({lane.x - inLane.pose.x, lane.z - inLane.pose.z});
        move(inLane, axes.right, offset);
        inLane.pose.yaw = lane.yaw;

        auto isInTheWay = [&](const Body& other)
        { return touching(inLane, other).has_value(); };

        return !(playerCar && isInTheWay(*playerCar))
               && std::ranges::none_of(
                   others, [&](const Body* other) { return isInTheWay(*other); })
               && std::ranges::none_of(world.getParkedBodies().getMoved(),
                                       isInTheWay,
                                       &ParkedBodies::MovedBody::body);
    }

    bool touchesPlayerCar(const Body& body) const
    {
        return playerCar && touching(body, *playerCar);
    }

    bool isInAnother(int index) const
    {
        constexpr auto deepestIgnored = 0.002;

        auto& body = struck[index].body;
        auto isIn = [&](const Body& other)
        {
            auto contact = touching(body, other);
            return contact && contact->depth > deepestIgnored;
        };

        for (auto other = 0; other < struck.size(); ++other)
            if (other != index && isIn(struck[other].body))
                return true;

        return std::ranges::any_of(others,
                                   [&](const Body* other) { return isIn(*other); })
               || std::ranges::any_of(parked, isIn)
               || std::ranges::any_of(fixed, isIn);
    }

    // One unmovable body can be added again by another, which does no harm.
    void addStandingNear(const Body& body)
    {
        constexpr auto reachInOneFrame = 10.0;

        auto middle = PlanVector {body.pose.x, body.pose.z};
        fixed.addFrom(world.getPosts().near(middle, reachInOneFrame));

        for (auto& other: world.getParkedBodies().near(middle, reachInOneFrame))
        {
            if (other.mass == Body::unmovable)
                fixed.add(other);
            else if (!isKnown(other.id))
                parked.add(other);
        }
    }

    bool isKnown(int id) const
    {
        return std::ranges::any_of(
                   parked, [id](const Body& known) { return known.id == id; })
               || std::ranges::any_of(struck,
                                      [id](const StruckBody& known)
                                      { return known.body.id == id; });
    }

    const CollisionWorld& world;
    const std::optional<Body>& playerCar;
    const eacp::Vector<StruckBody>& struck;

    // Posts, and parked cars that nothing can move.
    eacp::Vector<Body> fixed {};

    // The other parked cars near a struck body, until they are struck too.
    eacp::Vector<Body> parked {};

    // Those near a struck body that nothing has knocked away yet.
    eacp::Vector<Body*> others {};

    struct Start
    {
        CarPose pose;
        bool touchesPlayerCar = false;

        // It started inside another body, or touches one that needs room.
        bool needsRoom = false;
    };

    // Of each struck body, for the step.
    eacp::Vector<Start> starts {};
};

namespace
{
bool hasReachedLane(const StruckBody& struck)
{
    if (!struck.lane || struck.secondsSinceHit < 1.06
        || std::abs(struck.body.spin) > 0.079)
        return false;

    auto& pose = struck.body.pose;
    auto& lane = struck.lane->pose;
    auto offset = PlanAxes {lane.yaw}.acrossOf({pose.x - lane.x, pose.z - lane.z});

    return std::abs(offset) < 0.015
           && std::abs(angleBetween(pose.yaw, lane.yaw)) < 0.015;
}

void noteProgress(StruckBody& struck, double seconds)
{
    constexpr auto leastProgress = 0.5;

    auto& pose = struck.body.pose;
    auto& last = struck.lastProgress;

    if (std::hypot(pose.x - last.x, pose.z - last.z) > leastProgress)
    {
        last = {pose.x, pose.z};
        struck.secondsStuck = 0.0;
    }
    else if (struck.lane && struck.lane->wantedSpeed > fastestWaitingSpeed)
        struck.secondsStuck += seconds;
}

bool hasComeToRest(const StruckBody& struck)
{
    if (isMoving(struck.body))
        return false;

    return !struck.lane
           || (struck.lane->wantedSpeed <= fastestWaitingSpeed
               && struck.secondsSinceHit > 0.84);
}
} // namespace

bool isKnockedAway(const Body& before, const Body& after)
{
    return knockOf(before, after) >= leastKnock;
}

StruckBody* StruckBodies::find(int id)
{
    auto found = std::ranges::find(
        bodies, id, [](const StruckBody& struck) { return struck.body.id; });
    return found != bodies.end() ? &*found : nullptr;
}

void StruckBodies::strike(const Body& body)
{
    auto* struck = find(body.id);

    if (struck == nullptr)
    {
        bodies.add({.body = body, .hitStrength = leastKnock});
        return;
    }

    noteHit(*struck, knockOf(struck->body, body));
    struck->body = body;
    struck->isResting = false;
}

void StruckBodies::advance(const CollisionWorld& world,
                           std::span<Body> others,
                           const std::optional<Body>& playerCar,
                           double seconds)
{
    constexpr auto speedToSetOff = 0.22;
    auto scene = Scene {.world = world, .playerCar = playerCar, .struck = bodies};

    for (auto& struck: bodies)
        if (struck.isResting && struck.lane
            && struck.lane->wantedSpeed > speedToSetOff)
        {
            struck.isResting = false;
            struck.secondsSinceHit = 1.06;
        }

    for (auto& struck: bodies)
        if (!struck.isResting)
            scene.addStandingNear(struck.body);

    for (auto& other: others)
        if (std::ranges::any_of(bodies,
                                [&](const StruckBody& struck)
                                {
                                    return !struck.isResting
                                           && areNear(
                                               struck.body, other, neighbourReach);
                                }))
            scene.others.add(&other);

    auto numSteps = (int) std::ceil(seconds / longestStep - 1.0e-7);

    for (auto count = 0; count < numSteps; ++count)
        step(scene, seconds / numSteps);

    for (auto& struck: bodies)
        noteProgress(struck, seconds);
}

void StruckBodies::step(Scene& scene, double seconds)
{
    constexpr auto numPasses = 5;
    constexpr auto numPassesInPile = 10;

    scene.starts.clear();

    for (auto index = 0; index < bodies.size(); ++index)
    {
        auto& body = bodies[index].body;
        scene.starts.add({.pose = body.pose,
                          .touchesPlayerCar = scene.touchesPlayerCar(body),
                          .needsRoom = scene.isInAnother(index)});
    }

    for (auto& struck: bodies)
        if (!struck.isResting)
            roll(struck, seconds);

    auto passes = bodies.size() > 2 ? numPassesInPile : numPasses;
    auto isSettled = false;

    for (auto pass = 0; pass < passes && !isSettled; ++pass)
    {
        isSettled = true;

        for (auto index = bodies.size() - 1; index >= 0; --index)
        {
            if (bodies[index].isResting)
                continue;

            auto hasTouched = separateFromStruck(scene, index);
            hasTouched |= separateFromOthers(scene, index);
            hasTouched |= separateFromParked(scene, index);
            hasTouched |= separateFromFixed(scene, index);

            auto& body = bodies[index].body;
            hasTouched |= stayOnGround(body, scene.starts[index].pose, scene.world);

            if (scene.playerCar)
                hasTouched |= stayOutOf(body, *scene.playerCar);

            isSettled &= !hasTouched;
        }
    }

    if (!isSettled)
        holdWedged(scene);

    for (auto index = 0; index < bodies.size(); ++index)
    {
        auto& struck = bodies[index];

        if (struck.isResting)
            continue;

        auto isClear =
            isSettled
            || (!scene.touchesPlayerCar(struck.body) && !scene.isInAnother(index));
        struck.isBackInLane = hasReachedLane(struck) && scene.isLaneFree(struck);
        struck.isResting = isClear && hasComeToRest(struck);
    }
}

// The passes push a body that has no room back and forth between the others. It goes
// back to where it was clear of them, but one that needs room keeps what it gained.
void StruckBodies::holdWedged(const Scene& scene)
{
    auto shouldGoBack = [&](int index)
    {
        auto& start = scene.starts[index];

        if (start.touchesPlayerCar)
            return false;

        return scene.touchesPlayerCar(bodies[index].body)
               || (!start.needsRoom && scene.isInAnother(index));
    };

    auto held = eacp::Vector<int> {};

    for (auto hasChanged = true; hasChanged;)
    {
        hasChanged = false;

        for (auto index = 0; index < bodies.size(); ++index)
        {
            if (held.contains(index) || bodies[index].isResting
                || !shouldGoBack(index))
                continue;

            auto& body = bodies[index].body;
            body.pose = scene.starts[index].pose;
            body.velocity = {};
            body.spin = 0.0;
            held.add(index);
            hasChanged = true;
        }
    }
}

bool StruckBodies::separateFromFixed(const Scene& scene, int index)
{
    auto hasTouched = false;
    auto& struck = bodies[index];

    for (auto other: scene.fixed)
    {
        auto contact = touching(struck.body, other);

        if (!contact)
            continue;

        hasTouched = true;
        auto before = struck.body;
        applyImpulse(struck.body, other, *contact);
        noteHit(struck, knockOf(before, struck.body));
        move(struck.body, contact->normal, contact->depth + parkedGap);
    }

    return hasTouched;
}

bool StruckBodies::separateFromStruck(Scene& scene, int index)
{
    auto hasTouched = false;

    for (auto otherIndex = 0; otherIndex < bodies.size(); ++otherIndex)
    {
        auto& other = bodies[otherIndex];
        auto& body = bodies[index].body;
        auto isPairDoneElsewhere = !other.isResting && otherIndex > index;

        if (otherIndex == index || isPairDoneElsewhere)
            continue;

        auto contact = touching(body, other.body);

        if (!contact)
            continue;

        hasTouched = true;
        auto bodyBefore = body;
        auto otherBefore = other.body;

        auto needsRoom =
            scene.starts[index].needsRoom || scene.starts[otherIndex].needsRoom;
        scene.starts[index].needsRoom = needsRoom;
        scene.starts[otherIndex].needsRoom = needsRoom;

        if (other.isResting && needsRoom)
        {
            other.isResting = false;
            scene.addStandingNear(other.body);
        }

        if (!other.isResting)
            applyImpulse(body, other.body, *contact);
        else if (knock(body, other.body, *contact))
        {
            other.isResting = false;
            scene.addStandingNear(other.body);
        }

        noteHit(bodies[index], knockOf(bodyBefore, body));
        noteHit(other, knockOf(otherBefore, other.body));

        auto distance = contact->depth + parkedGap;
        auto share =
            other.isResting ? 1.0 : other.body.mass / (body.mass + other.body.mass);
        move(body, contact->normal, share * distance);
        move(other.body, contact->normal, (share - 1.0) * distance);
    }

    return hasTouched;
}

bool StruckBodies::separateFromOthers(Scene& scene, int index)
{
    auto hasTouched = false;

    for (auto otherIndex = 0; otherIndex < scene.others.size();)
    {
        auto& other = *scene.others[otherIndex];
        auto contact = touching(bodies[index].body, other);
        hasTouched |= contact.has_value();

        if (contact && pushAway(scene, index, other, *contact))
            scene.others.removeAt(otherIndex);
        else
            ++otherIndex;
    }

    return hasTouched;
}

bool StruckBodies::separateFromParked(Scene& scene, int index)
{
    auto hasTouched = false;

    for (auto otherIndex = 0; otherIndex < scene.parked.size();)
    {
        auto other = scene.parked[otherIndex];
        auto contact = touching(bodies[index].body, other);
        hasTouched |= contact.has_value();

        if (contact && pushAway(scene, index, other, *contact))
            scene.parked.removeAt(otherIndex);
        else
            ++otherIndex;
    }

    return hasTouched;
}

// Says whether `other` is a struck body from now on.
bool StruckBodies::pushAway(Scene& scene,
                            int index,
                            Body& other,
                            const BodyContact& contact)
{
    auto& body = bodies[index].body;
    auto bodyBefore = body;
    auto isKnocked = knock(body, other, contact);
    noteHit(bodies[index], knockOf(bodyBefore, body));
    move(body, contact.normal, contact.depth + parkedGap);

    if (!isKnocked || other.keepsLane)
        return false;

    strike(other);
    scene.addStandingNear(other);
    scene.starts.add({.pose = other.pose});
    return true;
}
} // namespace blendiny::Movement
