// Ported from Manhattan's city/roadActors.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "PushedPeople.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Pedestrians
{
namespace
{
// Metres from the player.
constexpr auto nearPlayer = 2.42;
constexpr auto mayBeTouching = 0.59;

constexpr auto leastOpacityToTouch = 0.24f;

// Between the middles of two people, one of whom is pushed into the other.
constexpr auto roomInACrowd = 0.414;
constexpr auto leastRoomInACrowd = 0.351;
constexpr auto leastRoomBesideThoseWhoStand = 0.327;

constexpr auto secondsHeld = 0.212;
constexpr auto secondsToFullReturn = 0.413;
constexpr auto returnPerSecond = 4.86;
constexpr auto settledPush = 0.001;

// Of those who come too close to a wall or a kerb while they are pushed.
constexpr auto squeezedOutPerSecond = 1.5;

constexpr auto floorRisePerSecond = 18.0;

// Of the city's clock, over which pushes are forgotten.
constexpr auto longestPause = 0.33;

// Of the shares of a stride's length.
constexpr auto blockedProgress = 0.15;

// Someone who gets nowhere for this long squeezes through, so that people can never
// lock the player in.
constexpr auto secondsToSqueeze = 0.6;
constexpr auto secondsToSqueezeThrough = 1.4;

// So that a body, and a car that waits half a hand inside the strip, stay apart.
constexpr auto clearOfStripsEdge = 0.49;

using Movement::PlanVector;

PlanVector plus(PlanVector a, PlanVector b)
{
    return {a.x + b.x, a.z + b.z};
}

PlanVector minus(PlanVector a, PlanVector b)
{
    return {a.x - b.x, a.z - b.z};
}

PlanVector times(PlanVector vector, double scale)
{
    return {vector.x * scale, vector.z * scale};
}

double productOf(PlanVector a, PlanVector b)
{
    return a.x * b.x + a.z * b.z;
}

double metresIn(PlanVector vector)
{
    return std::hypot(vector.x, vector.z);
}

// Of the direction, where `side` is 1, and to its right where it is -1.
PlanVector toTheLeft(PlanVector direction, double side = 1.0)
{
    return {direction.z * side, -direction.x * side};
}

PlanVector planOf(World::PointXZ point)
{
    return {point.x, point.z};
}

double risingBetween(double start, double end, double value)
{
    auto share = std::clamp((value - start) / (end - start), 0.0, 1.0);
    return share * share * (3.0 - 2.0 * share);
}

double signOr(double value, double leastSize, double otherwise)
{
    return std::abs(value) > leastSize ? std::copysign(1.0, value) : otherwise;
}

bool isOnStrip(const Traffic::CrossingInUse& strip, PlanVector from, PlanVector to)
{
    auto along = planOf(strip.along);
    auto centre = planOf(strip.centre);

    auto metresAcross = [&](PlanVector point)
    { return std::abs(productOf(minus(point, centre), toTheLeft(along))); };

    // Some paths run closer to the edge themselves.
    return metresAcross(to)
           <= std::max(strip.halfDepth - clearOfStripsEdge, metresAcross(from));
}
} // namespace

PushedPeople::Person::Person(const PedestrianAppearance& person, bool isNearPlayer)
    : id(person.id)
    , place(planOf(person.position))
    , forward {std::sin((double) person.heading), std::cos((double) person.heading)}
    , width(std::clamp((double) PersonShape::from(person.id).width, 0.8, 1.19))
    , preferredSide(person.id % 2 == 1 ? 1.0 : -1.0)
    , isTouchable(isNearPlayer && person.opacity >= leastOpacityToTouch)
{
}

PlanVector PushedPeople::Person::position() const
{
    return plus(place, push.offset);
}

double PushedPeople::Person::reachTowards(PlanVector direction) const
{
    constexpr auto player = 0.239;
    auto alongShoulders = std::abs(productOf(direction, toTheLeft(forward)));
    return player + width * (0.194 + 0.072 * alongShoulders);
}

double PushedPeople::Person::coreReach() const
{
    return 0.228 + 0.152 * width;
}

PushedPeople::PushedPeople(const Movement::CollisionWorld& worldToUse)
    : world(&worldToUse)
    , room(worldToUse)
{
}

void PushedPeople::update(eacp::Vector<PedestrianAppearance>& people,
                          std::optional<World::PointXZ> player,
                          double citySeconds,
                          const CrossingWalkers* crossingWalkers,
                          const CarInTheWay* car)
{
    room.setCar(car);
    auto seconds = citySeconds - lastUpdate.value_or(citySeconds);
    lastUpdate = citySeconds;

    if (seconds < 0.0 || seconds > longestPause)
    {
        nearby.clear();
        seconds = 0.0;
    }

    collect(people, player, crossingWalkers);

    for (auto& person: nearby)
    {
        goBack(person, seconds);
        keepInside(person, seconds);
    }

    if (player)
        for (auto& person: nearby)
            if (person.isTouchable)
                makeRoomFor(planOf(*player), person, seconds);

    for (auto& person: nearby)
    {
        if (person.push.isZero())
            continue;

        auto floorAt = [&](PlanVector point)
        { return (double) world->floorHeight(point.rounded()); };

        auto rise = floorAt(person.position()) - floorAt(person.place);
        person.push.height += (rise - person.push.height)
                              * (1.0 - std::exp(-floorRisePerSecond * seconds));
    }

    for (auto& person: nearby)
        if (!person.push.isZero())
            show(person,
                 *std::ranges::find(people, person.id, &PedestrianAppearance::id));
}

void PushedPeople::collect(const eacp::Vector<PedestrianAppearance>& people,
                           std::optional<World::PointXZ> player,
                           const CrossingWalkers* crossingWalkers)
{
    auto found = eacp::Vector<Person> {};

    for (auto& appearance: people)
    {
        auto isNear =
            player
            && metresIn(minus(planOf(appearance.position), planOf(*player)))
                   < nearPlayer;
        auto* push = pushOf(appearance.id);

        if (!isNear && push == nullptr)
            continue;

        auto& person = found.add(Person {appearance, isNear});

        if (push != nullptr)
            person.push = *push;

        if (crossingWalkers != nullptr)
            person.crossing = crossingWalkers->stripKeptClearFor(appearance.id);
    }

    nearby = std::move(found);
}

const PushedPeople::Push* PushedPeople::pushOf(std::uint32_t id) const
{
    auto found = std::ranges::find(nearby, id, &Person::id);
    return found == nearby.end() || found->push.isZero() ? nullptr : &found->push;
}

void PushedPeople::goBack(Person& person, double seconds) const
{
    auto& push = person.push;
    push.secondsUntouched += seconds;

    if (push.isZero() || push.secondsUntouched <= secondsHeld)
        return;

    auto rate =
        returnPerSecond
        * risingBetween(secondsHeld, secondsToFullReturn, push.secondsUntouched);
    push.offset = times(push.offset, std::exp(-rate * seconds));

    if (metresIn(push.offset) < settledPush)
        push = {};
}

void PushedPeople::keepInside(Person& person, double seconds) const
{
    constexpr auto shareKept = 0.95;

    auto& push = person.push;

    if (push.isZero() || hasRoom(person, push.offset))
        return;

    auto metres = metresIn(push.offset);
    auto left = metres - squeezedOutPerSecond * seconds;

    if (left < settledPush)
    {
        push = {};
        return;
    }

    push.offset = times(push.offset, left / metres);

    while (!push.isZero() && !isAllowed(person, push.offset))
    {
        push.offset = times(push.offset, shareKept);

        if (metresIn(push.offset) < settledPush)
            push = {};
    }
}

void PushedPeople::makeRoomFor(PlanVector player, Person& person, double seconds)
{
    constexpr auto givesPerSecond = 1.91;
    constexpr auto slidesPerSecond = 1.38;
    constexpr auto slidePerMetre = 0.991;
    constexpr auto spare = 0.005;
    constexpr auto onTopOfEachOther = 0.006;
    constexpr auto straightOn = 0.104;

    auto fromPlayer = minus(person.position(), player);
    auto distance = metresIn(fromPlayer);
    auto direction = distance > onTopOfEachOther
                         ? times(fromPlayer, 1.0 / distance)
                         : toTheLeft(person.forward, person.preferredSide);
    auto reach = person.reachTowards(direction);

    if (distance >= reach
        || (person.push.isZero() && isWallBetween(player, person.position())))
        return;

    auto across = productOf(direction, toTheLeft(person.forward));
    auto side =
        sideOf(person, direction, signOr(-across, straightOn, person.preferredSide));

    person.push.side = side;
    person.push.secondsUntouched = 0.0;

    auto metres = std::min(seconds * givesPerSecond, reach + spare - distance);
    auto away = times(direction, metres);
    auto aside = times(toTheLeft(direction, side),
                       std::min(seconds * slidesPerSecond, metres * slidePerMetre));

    if (shift(person, plus(away, aside), Neighbours::GiveWay)
        || shift(person, aside, Neighbours::GiveWay)
        || shift(person, away, Neighbours::GiveWay))
        return;

    shift(person, minus(away, aside), Neighbours::GiveWay);
}

PlanVector PushedPeople::walkInto(const Movement::CollisionWorld& walkerWorld,
                                  const Movement::Stride& stride)
{
    constexpr auto leastStride = 1e-5;
    constexpr auto straightOn = 0.061;
    constexpr auto runningSpeed = 3.7;
    constexpr auto givenWalking = 0.45;
    constexpr auto givenRunning = 0.57;
    constexpr auto givenAside = 0.679;
    constexpr auto slippedPerMetreLost = 0.657;

    auto wanted = minus(stride.to, stride.from);
    auto length = metresIn(wanted);

    if (length < leastStride)
        return stride.to;

    auto given =
        length > runningSpeed * stride.seconds ? givenRunning : givenWalking;
    auto squeeze =
        1.0
        - risingBetween(secondsToSqueeze, secondsToSqueezeThrough, secondsBlocked);
    auto move = wanted;
    auto hasTouched = false;

    for (auto& person: nearby)
    {
        auto toPerson = minus(person.position(), stride.from);
        auto distance = metresIn(toPerson);
        auto distanceAfter = metresIn(minus(toPerson, move));

        if (!person.isTouchable || distanceAfter > mayBeTouching
            || distance < leastStride)
            continue;

        auto direction = times(toPerson, 1.0 / distance);
        auto closing = productOf(direction, move);
        auto reach = person.reachTowards(direction) * squeeze;

        if (closing <= leastStride || distanceAfter >= reach
            || (person.push.isZero()
                && isWallBetween(stride.from, person.position())))
            continue;

        auto across = -productOf(move, toTheLeft(direction)) / length;
        auto side = sideOf(
            person, direction, signOr(across, straightOn, person.preferredSide));
        person.push.side = side;
        person.push.secondsUntouched = 0.0;

        auto overlap = std::min(closing, reach - distanceAfter);
        auto directness = closing / length;
        auto aside =
            times(toTheLeft(direction, side), overlap * directness * givenAside);

        if (!shift(person,
                   plus(times(direction, overlap * given), aside),
                   Neighbours::GiveWay))
            shift(person, aside, Neighbours::GiveWay);

        toPerson = minus(person.position(), stride.from);
        distance = metresIn(toPerson);
        hasTouched = true;

        if (distance < leastStride)
            continue;

        direction = times(toPerson, 1.0 / distance);
        auto along = productOf(move, direction);
        auto beside = productOf(move, toTheLeft(direction));
        auto free = std::max(
            0.0,
            distance - std::sqrt(std::max(0.0, reach * reach - beside * beside)));
        auto lost = std::max(0.0, along - free);
        auto slip = lost * slippedPerMetreLost * directness * directness;

        move = minus(minus(move, times(direction, lost)),
                     times(toTheLeft(direction, side), slip));
    }

    if (!hasTouched)
    {
        secondsBlocked = std::max(0.0, secondsBlocked - 2.0 * stride.seconds);
        return stride.to;
    }

    // Slipping past one person can lead into another who was looked at before.
    for (auto& person: nearby)
    {
        auto toPerson = minus(person.position(), stride.from);
        auto distance = metresIn(toPerson);
        auto reach = person.coreReach() * squeeze;

        if (!person.isTouchable || distance < leastStride
            || metresIn(minus(toPerson, move)) >= reach
            || (person.push.isZero()
                && isWallBetween(stride.from, person.position())))
            continue;

        auto direction = times(toPerson, 1.0 / distance);
        auto lost = productOf(move, direction) - std::max(0.0, distance - reach);

        if (lost > 0.0)
            move = minus(move, times(direction, lost));
    }

    auto forwards = times(wanted, 1.0 / length);
    move = minus(move, times(forwards, std::min(0.0, productOf(move, forwards))));

    if (auto metres = metresIn(move); metres > length)
        move = times(move, length / metres);

    auto end = walkerWorld.translate(stride.from, move, stride.feet);
    auto progress = productOf(minus(end, stride.from), forwards);

    if (progress < blockedProgress * length)
        secondsBlocked += stride.seconds;

    // The world can turn a stride round, along a wall.
    return progress < 0.0 ? stride.from : end;
}

double PushedPeople::sideOf(const Person& person,
                            PlanVector direction,
                            double preferredSide) const
{
    constexpr auto secondsOfOneTouch = 0.176;
    constexpr auto metresToLook = 0.364;

    if (!person.push.isZero() && person.push.secondsUntouched < secondsOfOneTouch)
        return person.push.side;

    auto isFree = [&](double side)
    {
        return hasRoom(person,
                       plus(person.push.offset,
                            times(toTheLeft(direction, side), metresToLook)));
    };

    return isFree(preferredSide) || !isFree(-preferredSide) ? preferredSide
                                                            : -preferredSide;
}

bool PushedPeople::shift(Person& person, PlanVector change, Neighbours neighbours)
{
    constexpr auto leastShift = 0.001;

    auto offset = plus(person.push.offset, change);

    if (auto metres = metresIn(offset); metres > furthestPush)
    {
        offset = times(offset, furthestPush / metres);
        change = minus(offset, person.push.offset);

        if (metresIn(change) < leastShift)
            return false;
    }

    if (!hasRoom(person, offset))
        return false;

    auto position = plus(person.place, offset);

    for (auto& other: nearby)
    {
        auto toOther = minus(other.position(), position);
        auto distance = metresIn(toOther);

        if (&other == &person || distance >= roomInACrowd || distance < leastShift
            || productOf(toOther, change) <= 0.0)
            continue;

        if (neighbours == Neighbours::StandStill)
        {
            if (distance < leastRoomBesideThoseWhoStand)
                return false;

            continue;
        }

        auto metres = std::min(roomInACrowd - distance, metresIn(change));
        other.push.secondsUntouched = 0.0;

        if (!shift(other, times(toOther, metres / distance), Neighbours::StandStill)
            && distance < leastRoomInACrowd)
            return false;
    }

    person.push.offset = offset;
    return true;
}

bool PushedPeople::isAllowed(const Person& person, PlanVector offset) const
{
    auto place = plus(person.place, offset);

    if (!person.crossing)
        return room.isOnSameGround(person.place.rounded(), place.rounded())
               && !world->isInsideBuilding(place.rounded());

    auto feet = world->floorHeight(person.place.rounded());
    return isOnStrip(*person.crossing, person.place, place)
           && world->canStand(place.rounded(), feet);
}

bool PushedPeople::hasRoom(const Person& person, PlanVector offset) const
{
    auto place = plus(person.place, offset).rounded();

    if (!isAllowed(person, offset))
        return false;

    return person.crossing ? room.isClearOfObstacles(place)
                           : room.fits(person.place.rounded(), place);
}

bool PushedPeople::isWallBetween(PlanVector a, PlanVector b) const
{
    constexpr auto share = 0.61;
    auto between = plus(a, times(minus(b, a), share));
    return world->getFootprints().contains(between.rounded());
}

void PushedPeople::show(const Person& person, PedestrianAppearance& appearance) const
{
    appearance.position = person.position().rounded();
    appearance.height += (float) person.push.height;
}
} // namespace blendiny::Pedestrians
