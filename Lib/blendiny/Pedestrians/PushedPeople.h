#pragma once

#include "CrossingWalkers.h"
#include "SidewalkRoom.h"

#include <blendiny/Movement/Crowd.h>

#include <cstdint>
#include <optional>

namespace blendiny::Pedestrians
{
// Lets a player on foot and the people near them bump into each other. Those who are
// pushed give way a little, and then go back to where they would have been. They stay
// on their sidewalk, or on the strip of road that cars keep clear for them. A player
// who stands still is never moved.
class PushedPeople final : public Movement::Crowd
{
public:
    // How far anyone is ever pushed, in metres.
    static constexpr auto furthestPush = 0.718;

    // Must outlive this.
    explicit PushedPeople(const Movement::CollisionWorld& worldToUse);

    // Call once per frame, with everyone where they would be if nobody had pushed
    // them, and moves those who are pushed. `player` is empty unless they are on foot.
    // The people at crossings must be up to date for the same clock. Nobody is pushed
    // into the car.
    void update(eacp::Vector<PedestrianAppearance>& people,
                std::optional<World::PointXZ> player,
                double citySeconds,
                const CrossingWalkers* crossingWalkers = nullptr,
                const CarInTheWay* car = nullptr);

    // Meets the people of the last update().
    Movement::PlanVector walkInto(const Movement::CollisionWorld& walkerWorld,
                                  const Movement::Stride& stride) override;

private:
    using PlanVector = Movement::PlanVector;

    struct Push
    {
        bool isZero() const { return offset.x == 0.0 && offset.z == 0.0; }

        PlanVector offset;

        // Of the player, on which the person goes by: 1 or -1.
        double side = 1.0;

        double secondsUntouched = 1.0;

        // From the floor that they would stand on.
        double height = 0.0;
    };

    struct Person
    {
        Person(const PedestrianAppearance& person, bool isNearPlayer);

        PlanVector position() const;

        // Between the two middles where the player touches this person from there,
        // given the direction to them.
        double reachTowards(PlanVector direction) const;

        // The same for the part of a body that never gives.
        double coreReach() const;

        std::uint32_t id = 0;
        PlanVector place;

        // Of length 1.
        PlanVector forward;

        double width = 1.0;
        double preferredSide = 1.0;
        bool isTouchable = false;

        // While they walk over the road.
        std::optional<Traffic::CrossingInUse> crossing;

        Push push;
    };

    enum class Neighbours
    {
        GiveWay,
        StandStill
    };

    void collect(const eacp::Vector<PedestrianAppearance>& people,
                 std::optional<World::PointXZ> player,
                 const CrossingWalkers* crossingWalkers);
    const Push* pushOf(std::uint32_t id) const;

    void goBack(Person& person, double seconds) const;
    void keepInside(Person& person, double seconds) const;
    void makeRoomFor(PlanVector player, Person& person, double seconds);
    void show(const Person& person, PedestrianAppearance& appearance) const;

    // False when the person has no room for it, and stays.
    bool shift(Person& person, PlanVector change, Neighbours neighbours);

    // Of the player, on which the person can best go by.
    double sideOf(const Person& person,
                  PlanVector direction,
                  double preferredSide) const;

    // Where somebody can stand at all, and where they have enough room.
    bool isAllowed(const Person& person, PlanVector offset) const;
    bool hasRoom(const Person& person, PlanVector offset) const;

    bool isWallBetween(PlanVector a, PlanVector b) const;

    const Movement::CollisionWorld* world = nullptr;
    SidewalkRoom room;

    // Those near the player, and those who are still pushed.
    eacp::Vector<Person> nearby;

    std::optional<double> lastUpdate;

    // How long the player has walked against people without getting on.
    double secondsBlocked = 0.0;
};
} // namespace blendiny::Pedestrians
