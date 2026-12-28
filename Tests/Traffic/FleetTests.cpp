#include "Common.h"

#include <blendiny/Traffic/Fleet.h>

using namespace nano;
using namespace blendiny::Traffic;

namespace FleetTests
{
using Indices = eacp::Vector<VehicleIndex>;

Vehicle vehicleAt(RoadPlace place)
{
    auto vehicle = Vehicle {};
    vehicle.place = place;
    return vehicle;
}

auto tOrder = test("Fleet/roadsListTheRearmostVehicleFirst") = []
{
    auto graph =
        TrafficTests::graphOf({TrafficTests::laneAlong(1, {{0, 0}, {100, 0}}),
                               TrafficTests::laneAlong(2, {{100, 0}, {200, 0}})});
    auto fleet = Fleet {graph};

    fleet.add(vehicleAt({0, 50.0}));
    fleet.add(vehicleAt({0, 20.0}));
    fleet.add(vehicleAt({1, 5.0}));
    fleet.add(vehicleAt({0, 30.0}));
    check(fleet.onRoad(0) == Indices {1, 3, 0});
    check(fleet.onRoad(1) == Indices {2});

    fleet[0].place = {1, 2.0};
    fleet[1].place = {0, 40.0};
    fleet.updateRoads();
    check(fleet.onRoad(0) == Indices {3, 1});
    check(fleet.onRoad(1) == Indices {0, 2});

    fleet.removeIf([](const Vehicle& vehicle) { return vehicle.place.road == 0; });
    check(fleet.size() == 2);
    check(fleet.onRoad(0).empty());
    check(fleet.onRoad(1) == Indices {0, 1});
};
} // namespace FleetTests
