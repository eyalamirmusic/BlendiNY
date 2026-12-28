#include "ParkedCars.h"

#include <blendiny/Movement/Body.h>
#include <blendiny/Traffic/VehicleKinds.h>
#include <blendiny/World/Angles.h>
#include <blendiny/World/SohoLanes.h>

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

// The coordinate as the lane's data has it, without the error of a float.
double asWritten(float coordinate)
{
    constexpr auto farthestWithMillimetres = 2048.f;
    auto stepsPerMetre =
        std::abs(coordinate) < farthestWithMillimetres ? 1000.0 : 100.0;

    return std::round(coordinate * stepsPerMetre) / stepsPerMetre;
}

// `index` is the car's in the survey of its lane.
std::uint32_t seedOf(const World::TrafficLane& lane, PointXZ position, int index)
{
    auto start = lane.path[0];

    auto surveyed = [](float coordinate, float laneCoordinate)
    {
        auto centimetres = std::round((coordinate - laneCoordinate) * 100.f);
        return asWritten(laneCoordinate) + centimetres * 0.01;
    };

    auto rounded = [](double value)
    { return (std::uint32_t) (std::int64_t) std::floor(value + 0.5); };

    return ((std::uint32_t) lane.id * 7399031u)
           ^ ((std::uint32_t) (index + 9) * 19349663u)
           ^ rounded(surveyed(position.x, start.x) * 89.0)
           ^ rounded(surveyed(position.z, start.z) * 971.0);
}

// The survey tells the model and the paint, and the seed the rest.
Traffic::VehicleDraw surveyedDraw(const World::TrafficLane& lane,
                                  const World::ParkedCar& car,
                                  int index)
{
    auto random = Traffic::LaneRandom::withSeed(seedOf(lane, car.position, index));
    auto draw =
        Traffic::drawVehicle(random, Traffic::VehicleMix::Parked, car.position);

    draw.kind = kindOf(car);

    if (draw.kind.model != VehicleModel::Truck)
        draw.kind.shell = Traffic::privateShell(draw.kind.model, draw.spin);

    return draw;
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
        auto surveyed = survey.carsBeside(lane);

        for (auto index = 0; index < surveyed.size(); ++index)
        {
            auto& car = surveyed[index];

            if (isBehindPosts(lane.id, car.position) || !canPark(car.position))
                continue;

            auto place = add(standing(kindOf(car), car.position, car.yaw));
            rows[lane.id].surveyed.add({place, surveyedDraw(lane, car, index)});
        }
    }

    void fillStalls(const World::TrafficLane& lane)
    {
        auto random = Traffic::LaneRandom {lane.id};

        for (auto& stall: lane.stalls)
        {
            auto randomForDelivery = random;
            auto drawn = Traffic::drawVehicle(
                random, Traffic::VehicleMix::Parked, stall.position);
            auto kind = stall.shell
                            ? Traffic::drawDeliveryKind(randomForDelivery,
                                                        (VehicleShell) *stall.shell)
                            : drawn.kind;
            auto car = standing(kind, stall.position, stall.yaw);

            if (!World::isOnBroadwaysAddedLane(lane.id, stall.position)
                && canPark(stall.position) && !overlapsAnother(car))
                rows[lane.id].inStalls.add(
                    {add(car), drawn, stall.shell.has_value()});
        }
    }

    void restyleLookalikes()
    {
        for (auto& [lane, row]: rows)
        {
            auto looks = ParkedLooks {};
            restyle(row.inStalls, looks);
            looks.completeDeliveries();
            restyle(row.surveyed, looks);
        }
    }

    ParkedCars cars;

private:
    struct Place
    {
        TileKey tile;
        int index = 0;
    };

    struct ParkedDraw
    {
        Place place;
        Traffic::VehicleDraw drawn;
        bool makesWayForDelivery = false;
    };

    // Beside one lane.
    struct Row
    {
        eacp::Vector<ParkedDraw> inStalls;
        eacp::Vector<ParkedDraw> surveyed;
    };

    void restyle(const eacp::Vector<ParkedDraw>& parked, ParkedLooks& looks)
    {
        for (auto& [place, drawn, makesWay]: parked)
        {
            auto& car = cars[place.tile][place.index];
            auto look = looks.add({drawn, car.position, car.forward, makesWay});

            if (!makesWay)
                car.look = look;
        }
    }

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

    Place add(const VehicleAppearance& car)
    {
        auto tile = tileAt(car.position);
        auto& tileCars = cars[tile];
        tileCars.add({car, {car.kind.shell, car.kind.paint}});

        return {tile, tileCars.size() - 1};
    }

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

    // By the lane's id.
    std::map<int, Row> rows;
};

VehicleAppearance drawnAppearanceOf(const StandingCar& car)
{
    auto drawn = VehicleAppearance {car};
    drawn.kind.shell = car.look.shell;
    drawn.kind.paint = car.look.paint;
    return drawn;
}
} // namespace

ParkedCars parkedCarsOf(const eacp::Vector<World::Tile>& tiles,
                        const World::CurbFleet& survey,
                        const Movement::CollisionWorld& world)
{
    auto park = CarPark {world};
    auto soho = World::SohoLanes::create();

    for (auto& tile: tiles)
        for (auto& lane: tile.trafficLanes)
            park.addSurveyed(lane, survey);

    for (auto& lane: soho.lanes)
        park.addSurveyed(lane, survey);

    for (auto& tile: tiles)
        for (auto& lane: tile.trafficLanes)
            park.fillStalls(lane);

    for (auto& lane: soho.lanes)
        park.fillStalls(lane);

    park.restyleLookalikes();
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
            instances.add(Render::CarInstance::from(drawnAppearanceOf(car),
                                                    Render::CarLamps::Off));
    }

    return tiles;
}
} // namespace blendiny::City
