#include "Sight.h"

#include <blendiny/Render/CarShader.h>

#include <cmath>

using namespace blendiny;
using EACPModels::Blocks::Frustum;

Sight::Sight(const View::CameraPose& camera, float aspectRatio)
    : eye(camera.position)
    , frustum(Frustum::fromViewProjection(camera.getViewProjection(aspectRatio)))
{
}

bool Sight::canSee(const Movement::Body& car, const World::Terrain& terrain) const
{
    constexpr auto reachWithShadow = 12.f;

    auto position = Movement::PlanVector {car.pose.x, car.pose.z}.rounded();
    auto distance = std::hypot(position.x - eye.x, position.z - eye.z);

    if (distance < alwaysSeenWithin)
        return true;

    return distance < Render::carFadeEnd
           && frustum.containsSphere(
               {position.x, terrain.heightAt(position), position.z},
               reachWithShadow);
}
