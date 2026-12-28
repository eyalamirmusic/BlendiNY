#pragma once

#include <blendiny/World/Terrain.h>

#include <algorithm>

namespace blendiny::City
{
// How steeply an object leans: over its own width, and no more than it can stand on.
struct SlopeProbe
{
    // Metres of rise per metre along a unit vector.
    float along(World::PointXZ axis) const
    {
        const auto heightAt = [&](float distance)
        {
            return terrain.heightAt(
                {position.x + axis.x * distance, position.z + axis.z * distance});
        };

        return std::clamp((heightAt(reach) - heightAt(-reach)) / (2.f * reach),
                          -steepest,
                          steepest);
    }

    const World::Terrain& terrain;
    World::PointXZ position;
    float reach = 1.f;
    float steepest = 0.f;
};
} // namespace blendiny::City
