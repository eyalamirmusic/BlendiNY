#include "Common.h"

#include <blendiny/Traffic/LaneRandom.h>
#include <blendiny/Traffic/VehicleAppearance.h>

using namespace nano;
using namespace blendiny::Traffic;

namespace VehicleTests
{
using TrafficTests::isNear;

auto tRandom = test("LaneRandom/givesBlendisNumbers") = []
{
    auto first = LaneRandom {1};
    check(isNear(first.next(), 0.884282, 1.0e-6));
    check(isNear(first.next(), 0.694354, 1.0e-6));
    check(isNear(first.next(), 0.317069, 1.0e-6));

    auto seventh = LaneRandom {7};
    check(isNear(seventh.next(), 0.501504, 1.0e-6));
    check(isNear(seventh.next(), 0.515035, 1.0e-6));
    check(isNear(seventh.next(), 0.637070, 1.0e-6));
};

auto tAppearance = test("VehicleAppearance/followsTheRoadAndTheGround") = []
{
    auto graph = TrafficTests::graphOf(
        {TrafficTests::laneAlong(1, {{-2000, -12000}, {-2000, -12100}})});
    auto terrain = blendiny::World::Terrain::embedded();

    auto vehicle = Vehicle {};
    vehicle.place = {0, 40.0};
    vehicle.metresTravelled = 0.331;
    vehicle.brakeLampSeconds = 0.1;

    auto appearance = appearanceOf(vehicle, graph, terrain);
    check(TrafficTests::isNearPoint(appearance.position, {-2000, -12040}));
    check(TrafficTests::isNearPoint(appearance.forward, {0, -1}));
    check(isNear(appearance.wheelTurn, 1.0));
    check(appearance.isBraking);
    check(appearance.indicator == Turn::None);

    auto rise =
        terrain.heightAt({-2000, -12041.7f}) - terrain.heightAt({-2000, -12038.3f});
    check(isNear(appearance.height, terrain.heightAt({-2000, -12040}) - 0.145));
    check(rise != 0.f);
    check(isNear(appearance.pitch, rise / 3.4f));
    check(appearance.steering == 0.f);
};

auto tSteering = test("VehicleAppearance/frontWheelsFollowTheBendOfTheRoad") = []
{
    auto terrain = blendiny::World::Terrain::embedded();

    auto steeringOnTheWayTo = [&](float x)
    {
        auto graph = TrafficTests::graphOf({TrafficTests::laneAlong(
            1, {{-2000, -12000}, {-2000, -12050}, {x, -12100}})});
        auto vehicle = Vehicle {};
        vehicle.place = {0, 50.0};
        return appearanceOf(vehicle, graph, terrain).steering;
    };

    check(steeringOnTheWayTo(-2030) > 0.05f);
    check(steeringOnTheWayTo(-1970) < -0.05f);
};

auto tWheelRate = test("VehicleAppearance/wheelsTurnAtTheRateForTheirRadius") = []
{
    auto graph = TrafficTests::graphOf(
        {TrafficTests::laneAlong(1, {{-2000, -12000}, {-2000, -12100}})});
    auto terrain = blendiny::World::Terrain::embedded();

    for (auto shell = 0; shell < numVehicleShells; ++shell)
    {
        auto vehicle = Vehicle {};
        vehicle.kind.shell = (VehicleShell) shell;
        vehicle.place = {0, 40.0};
        vehicle.metresTravelled = 1.5;

        auto turn = 1.5 / sizeOf((VehicleShell) shell).wheelRadius;
        auto appearance = appearanceOf(vehicle, graph, terrain);
        check(isNear(appearance.wheelTurn, turn, 1.0e-4));
    }
};
} // namespace VehicleTests
