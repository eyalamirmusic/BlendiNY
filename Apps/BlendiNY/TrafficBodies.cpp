#include "TrafficBodies.h"

#include <blendiny/Movement/CarContact.h>
#include <blendiny/Movement/PlanAxes.h>

#include <cmath>

using namespace blendiny;

namespace
{
Movement::Body bodyOf(const Traffic::VehicleAppearance& car,
                      const Traffic::Vehicle& vehicle)
{
    auto size = Traffic::sizeOf(car.kind.shell);
    auto pose = Movement::CarPose {.x = car.position.x,
                                   .z = car.position.z,
                                   .yaw = std::atan2(car.forward.x, -car.forward.z)};

    auto body = Movement::Body::box(
        pose, size.length / 2.0, size.width / 2.0, Traffic::massOf(car.kind));

    body.id = -1 - vehicle.number;
    body.velocity = {car.forward.x * vehicle.speed, car.forward.z * vehicle.speed};
    body.keepsLane = car.kind.shell == Traffic::VehicleShell::SchoolBus;
    return body;
}
} // namespace

int vehicleNumberOf(const Movement::Body& body)
{
    return -1 - body.id;
}

int parkedCarNumberOf(const Movement::Body& body)
{
    return body.id - 1;
}

Traffic::PlayerCar obstacleOf(const Movement::Body& body,
                              const World::Terrain& terrain)
{
    auto position = Movement::PlanVector {body.pose.x, body.pose.z}.rounded();

    return {.position = position,
            .forward = Movement::PlanAxes {body.pose.yaw}.forward.rounded(),
            .velocity = body.velocity.rounded(),
            .length = 2.0 * body.halfLength,
            .width = 2.0 * body.halfWidth,
            .roadHeight = terrain.heightAt(position)};
}

eacp::Vector<Movement::Body> bodiesOf(const Traffic::Traffic& traffic)
{
    auto& appearances = traffic.getAppearances();
    auto bodies = eacp::Vector<Movement::Body> {};
    bodies.reserve(appearances.size());

    for (auto index = 0; index < appearances.size(); ++index)
        bodies.add(bodyOf(appearances[index], traffic.getFleet()[index]));

    return bodies;
}

Traffic::PlayerCar playerCarOf(const Movement::Car& car,
                               const World::Terrain& terrain)
{
    return obstacleOf(Movement::bodyOf(car), terrain);
}
