#include "ParkedCars.h"

#include <blendiny/Movement/Body.h>
#include <blendiny/Traffic/VehicleKinds.h>
#include <blendiny/World/Angles.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace blendiny::City
{
using Traffic::VehicleAppearance;
using Traffic::VehicleKind;
using Traffic::VehicleModel;
using Traffic::VehicleShell;
using World::PointXZ;
using World::TileKey;

namespace
{
VehicleKind kindOf(const World::ParkedCar& car)
{
    auto shell = (VehicleShell) car.shell;
    auto isTruck = shell >= VehicleShell::ParcelTruck;

    return {.model = isTruck ? VehicleModel::Truck : (VehicleModel) car.shell,
            .shell = shell,
            .paint = Traffic::paintFromHex(car.colour)};
}

// The south kerb of Exchange Place, which posts keep clear of cars.
bool isBehindPosts(int laneId, PointXZ position)
{
    constexpr auto exchangePlaceLane = 2693;

    auto kerb = 1959.13 - 0.146 * (position.x - 442.085);
    return laneId == exchangePlaceLane && position.x >= 416.68
           && position.x <= 460.45 && std::abs(position.z - kerb) < 0.34;
}

TileKey tileAt(PointXZ position)
{
    auto indexOf = [](float metres)
    { return (int) std::floor(metres / (float) TileKey::sizeInMetres); };

    return {indexOf(position.x), indexOf(position.z)};
}

Movement::Body bodyOf(const VehicleAppearance& car)
{
    auto size = Traffic::sizeOf(car.kind.shell);

    auto body =
        Movement::Body::box({.x = car.position.x,
                             .z = car.position.z,
                             .yaw = std::atan2(car.forward.x, -car.forward.z)},
                            size.length / 2.f,
                            size.width / 2.f,
                            Traffic::massOf(car.kind));

    body.isParked = true;
    return body;
}

bool overlap(const VehicleAppearance& car, const VehicleAppearance& other)
{
    constexpr auto longestReach = 8.f;

    return std::abs(car.position.x - other.position.x) < longestReach
           && std::abs(car.position.z - other.position.z) < longestReach
           && Movement::contactBetween(bodyOf(car), bodyOf(other)).has_value();
}

class CarPark
{
public:
    explicit CarPark(const Movement::CollisionWorld& worldToUse)
        : world(worldToUse)
    {
    }

    void addSurveyed(const World::TrafficLane& lane, const World::CurbFleet& survey)
    {
        for (auto& car: survey.carsBeside(lane))
            if (!isBehindPosts(lane.id, car.position) && canPark(car.position))
                add(standing(kindOf(car), car.position, car.yaw));
    }

    void fillStalls(const World::TrafficLane& lane)
    {
        auto random = Traffic::LaneRandom {lane.id};

        for (auto& stall: lane.stalls)
        {
            auto kind = Traffic::drawVehicleKind(
                random, Traffic::VehicleMix::Parked, stall.position);
            auto car = standing(kind, stall.position, stall.yaw);

            if (canPark(stall.position) && !overlapsAnother(car))
                add(car);
        }
    }

    ParkedCars cars;

private:
    bool canPark(PointXZ position) const
    {
        return world.isRoad(position) && !world.getFootprints().contains(position);
    }

    VehicleAppearance
        standing(const VehicleKind& kind, PointXZ position, float yaw) const
    {
        auto forward = World::localZAxis(yaw);
        auto slope = Traffic::roadSlopeAt(world.getTerrain(), {position, forward});

        return {.kind = kind,
                .position = position,
                .height = slope.height,
                .forward = forward,
                .pitch = slope.pitch};
    }

    void add(const VehicleAppearance& car) { cars[tileAt(car.position)].add(car); }

    bool overlapsAnother(const VehicleAppearance& car) const
    {
        auto [column, row] = tileAt(car.position);

        for (auto i = column - 1; i <= column + 1; ++i)
            for (auto j = row - 1; j <= row + 1; ++j)
                if (overlapsAnotherIn({i, j}, car))
                    return true;

        return false;
    }

    bool overlapsAnotherIn(TileKey tile, const VehicleAppearance& car) const
    {
        auto found = cars.find(tile);

        return found != cars.end()
               && std::ranges::any_of(found->second,
                                      [&](const VehicleAppearance& other)
                                      { return overlap(car, other); });
    }

    const Movement::CollisionWorld& world;
};
} // namespace

ParkedCars parkedCarsOf(const eacp::Vector<World::Tile>& tiles,
                        const World::CurbFleet& survey,
                        const Movement::CollisionWorld& world)
{
    auto park = CarPark {world};

    for (auto& tile: tiles)
        for (auto& lane: tile.trafficLanes)
            park.addSurveyed(lane, survey);

    for (auto& tile: tiles)
        for (auto& lane: tile.trafficLanes)
            park.fillStalls(lane);

    return std::move(park.cars);
}

eacp::Vector<Movement::Body> bodiesOf(const ParkedCars& cars)
{
    auto bodies = eacp::Vector<Movement::Body> {};

    for (auto& [key, tileCars]: cars)
    {
        for (auto& car: tileCars)
        {
            auto& body = bodies.create(bodyOf(car));
            body.id = bodies.size();
        }
    }

    return bodies;
}

eacp::Vector<eacp::Vector<Render::CarInstance>>
    carInstancesOf(const ParkedCars& cars)
{
    auto tiles = eacp::Vector<eacp::Vector<Render::CarInstance>> {};
    tiles.reserve((int) cars.size());

    for (auto& [key, tileCars]: cars)
    {
        auto& instances = tiles.create();
        instances.reserve(tileCars.size());

        for (auto& car: tileCars)
            instances.add(Render::CarInstance::from(car, Render::CarLamps::Off));
    }

    return tiles;
}
} // namespace blendiny::City
