#pragma once

#include <blendiny/Traffic/VehicleKinds.h>

namespace blendiny::City
{
// What a parked car shows. Its size and weight stay those of its VehicleKind.
struct ParkedLook
{
    bool operator==(const ParkedLook&) const = default;

    Traffic::VehicleShell shell = Traffic::VehicleShell::Saloon;
    Traffic::VehiclePaint paint;
};

struct CarToPark
{
    Traffic::VehicleDraw drawn;
    World::PointXZ position;

    // Of length 1, towards the car's front.
    World::PointXZ forward {0.f, -1.f};

    // Whether another vehicle takes its place at completeDeliveries(). Until then the
    // cars added after it differ from this one.
    bool makesWayForDelivery = false;
};

// Gives the cars parked beside one lane bodies and paints that differ from those of
// their neighbours. The looks depend on the order in which the cars are added.
class ParkedLooks
{
public:
    ParkedLook add(const CarToPark& car);
    void completeDeliveries();

private:
    struct Neighbour
    {
        CarToPark car;
        ParkedLook look;
    };

    struct Surroundings;

    Surroundings surroundingsOf(const CarToPark& car) const;

    eacp::Vector<Neighbour> neighbours;
};
} // namespace blendiny::City
