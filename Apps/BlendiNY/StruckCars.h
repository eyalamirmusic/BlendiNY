#pragma once

#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/Movement/StruckBodies.h>
#include <blendiny/Traffic/Traffic.h>

// The moving cars that a hit has knocked off their lanes, until they are back, and
// the parked ones that still slide. While there are none, it leaves the traffic
// alone. Bodies are those of bodiesOf(Traffic).
class StruckCars
{
public:
    // Moves the world's parked bodies, if it lets them move.
    explicit StruckCars(blendiny::Movement::CollisionWorld& worldToUse);

    // Call after each update of the traffic, with its bodies, which then match the
    // struck cars. The player's car has to be where it was when it last pushed one.
    void advance(blendiny::Traffic::Traffic& traffic,
                 eacp::Vector<blendiny::Movement::Body>& bodies,
                 const blendiny::Movement::Car* playerCar,
                 double seconds);

    // Takes over the bodies that a car ran into, with their new velocities.
    void strike(blendiny::Traffic::Traffic& traffic,
                eacp::Vector<blendiny::Movement::Body>& bodies,
                std::span<const blendiny::Movement::Body> pushed);

    int size() const { return (int) (struck.end() - struck.begin()); }

    // The moving cars that have to wait before they can return to their lanes.
    eacp::Vector<blendiny::Movement::Body> standingCars() const;

    // Those that something solid has kept from driving back for a long time.
    eacp::Vector<blendiny::Movement::Body> stuckCars() const;

private:
    void steerToLanes(const blendiny::Traffic::Traffic& traffic);
    void placeIn(blendiny::Traffic::Traffic& traffic) const;
    void moveParkedCars();

    blendiny::Movement::CollisionWorld& world;
    blendiny::Movement::StruckBodies struck;
};
