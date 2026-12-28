#pragma once

#include <blendiny/Movement/Body.h>
#include <blendiny/View/CameraPose.h>
#include <blendiny/World/Terrain.h>

#include <EACPModelsBlocks/Culling/Frustum.h>

// Which cars someone could notice, even just by turning round.
class Sight
{
public:
    // Metres. Closer cars count as seen wherever the camera looks.
    static constexpr auto alwaysSeenWithin = 150.0;

    Sight(const blendiny::View::CameraPose& camera, float aspectRatio);

    // Buildings in between do not count.
    bool canSee(const blendiny::Movement::Body& car,
                const blendiny::World::Terrain& terrain) const;

private:
    eacp::Maths::Vec3 eye;
    EACPModels::Blocks::Frustum frustum;
};
