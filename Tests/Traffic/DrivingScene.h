#pragma once

#include "Common.h"

#include <blendiny/Traffic/Following.h>
#include <blendiny/Traffic/Junctions.h>

#include <algorithm>

namespace TrafficTests
{
constexpr auto cruisingSpeed = 7.8;

// Vehicles that obey the junctions and keep their distance from each other.
struct DrivingScene
{
    using ActiveRoads = blendiny::Traffic::ActiveRoads;
    using Fleet = blendiny::Traffic::Fleet;
    using Junctions = blendiny::Traffic::Junctions;
    using MotionPlan = blendiny::Traffic::MotionPlan;
    using RoadGraph = blendiny::Traffic::RoadGraph;
    using RoadIndex = blendiny::Traffic::RoadIndex;
    using Vehicle = blendiny::Traffic::Vehicle;
    using VehicleIndex = blendiny::Traffic::VehicleIndex;

    explicit DrivingScene(RoadGraph graphToUse)
        : graph(std::move(graphToUse))
        , roads(ActiveRoads::wholeCity(graph))
        , fleet(graph)
        , junctions(roads)
    {
    }

    explicit DrivingScene(const eacp::Vector<blendiny::World::TrafficLane>& lanes)
        : DrivingScene(graphOf(lanes))
    {
    }

    VehicleIndex add(RoadIndex road, double distance, double speed = cruisingSpeed)
    {
        auto vehicle = Vehicle {};
        vehicle.place = {road, distance};
        vehicle.speed = speed;
        vehicle.cruisingSpeed = speed;
        fleet.add(vehicle);
        return fleet.size() - 1;
    }

    double lengthOf(VehicleIndex index) const { return fleet[index].size().length; }

    // Puts the front this far before the stop line at the road's end.
    VehicleIndex
        addBeforeLine(RoadIndex road, double clearance, double speed = cruisingSpeed)
    {
        auto index = add(road, 0.0, speed);
        fleet[index].place.distance = graph[road].length - graph[road].stopDistance
                                      - lengthOf(index) * 0.5 - clearance;
        fleet.updateRoads();
        return index;
    }

    MotionPlan planOf(VehicleIndex index)
    {
        auto leader = blendiny::Traffic::findLeader(fleet, roads, index);
        auto plan = blendiny::Traffic::planBehind(fleet[index], leader);
        junctions.plan(fleet, index, leader, plan);
        return plan;
    }

    MotionPlan firstPlanAt(double citySeconds, VehicleIndex index = 0)
    {
        junctions.beginStep(fleet, citySeconds, 1.0 / 60.0);
        return planOf(index);
    }

    eacp::Vector<MotionPlan> planAll(double seconds)
    {
        junctions.beginStep(fleet, time, seconds);
        auto plans = eacp::Vector<MotionPlan> {};

        for (auto index = 0; index < fleet.size(); ++index)
            plans.add(planOf(index));

        return plans;
    }

    void moveAll(const eacp::Vector<MotionPlan>& plans, double seconds)
    {
        for (auto index = 0; index < fleet.size(); ++index)
            move(fleet[index], plans[index], seconds);

        fleet.removeIf([this](const Vehicle& vehicle) { return hasLeft(vehicle); });
        time += seconds;
    }

    bool hasLeft(const Vehicle& vehicle) const
    {
        return vehicle.place.distance >= graph[vehicle.place.road].length;
    }

    void step(double seconds) { moveAll(planAll(seconds), seconds); }

    void move(Vehicle& vehicle, const MotionPlan& plan, double seconds) const
    {
        blendiny::Traffic::drive(vehicle, plan, roads, seconds);
    }

    // From the front to the line of the vehicle's own road.
    double clearanceOf(VehicleIndex index) const
    {
        auto& vehicle = fleet[index];
        auto& road = graph[vehicle.place.road];
        return road.length - road.stopDistance - lengthOf(index) * 0.5
               - vehicle.place.distance;
    }

    bool overlap(const Vehicle& a, const Vehicle& b) const
    {
        auto poseA = graph.poseAt(a.place);
        auto poseB = graph.poseAt(b.place);
        auto cosine = std::abs(directionCosine(poseA.direction, poseB.direction));
        auto sine = std::sqrt(std::max(0.0, 1.0 - cosine * cosine));
        auto dx = (double) poseB.position.x - poseA.position.x;
        auto dz = (double) poseB.position.z - poseA.position.z;

        auto isApartAlongSidesOf = [&](blendiny::World::PointXZ forward,
                                       const Vehicle& own,
                                       const Vehicle& other)
        {
            auto along = std::abs(dx * forward.x + dz * forward.z);
            auto across = std::abs(dx * forward.z - dz * forward.x);
            auto size = own.size();
            auto otherSize = other.size();
            auto reachAlong =
                size.length + otherSize.length * cosine + otherSize.width * sine;
            auto reachAcross =
                size.width + otherSize.length * sine + otherSize.width * cosine;

            return along * 2.0 >= reachAlong || across * 2.0 >= reachAcross;
        };

        return !isApartAlongSidesOf(poseA.direction, a, b)
               && !isApartAlongSidesOf(poseB.direction, b, a);
    }

    bool anyOverlap() const
    {
        for (auto a = 0; a < fleet.size(); ++a)
            for (auto b = a + 1; b < fleet.size(); ++b)
                if (overlap(fleet[a], fleet[b]))
                    return true;

        return false;
    }

    RoadGraph graph;
    ActiveRoads roads;
    Fleet fleet;
    Junctions junctions;
    double time = 0.0;
};
} // namespace TrafficTests
