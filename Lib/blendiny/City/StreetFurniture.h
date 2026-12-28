#pragma once

#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/Render/StreetObjectRenderer.h>
#include <blendiny/World/Tile.h>

namespace blendiny::City
{
// sRGB, of the lamps at subway stairs: where one can enter, and at exits only.
inline constexpr auto subwayEntryLamp = 0x087449u;
inline constexpr auto subwayExitLamp = 0xab3930u;

// The tiles' street furniture on the ground, without the traffic lights, and
// sportsObjectsOf() their amenities, for StreetObjectRenderer::setObjects(). One list
// per tile that has any.
eacp::Vector<eacp::Vector<Render::StreetObject>>
    streetFurnitureOf(const eacp::Vector<World::Tile>& tiles,
                      const Movement::CollisionWorld& world);
} // namespace blendiny::City
