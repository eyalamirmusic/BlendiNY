#pragma once

#include <blendiny/Bridges/Bridge.h>
#include <blendiny/Movement/Posts.h>
#include <blendiny/World/Tile.h>

namespace blendiny::City
{
// The tiles' traffic lights and street furniture, for CollisionWorld::setPosts().
// What poles hold is overhead and left out. A bench or a rack is a row of posts too
// close together to pass between, and cars drive through racks. Kiosks, newsstands and
// both kinds of subway entrance are filled with posts; a bus shelter is open in front.
// So are the bridges' footprints that rise from the ground, and the fences, nets,
// walls, poles and climbing frames of sports grounds. Of the street walls, only
// rectangles so narrow that they fit between a car's wheels are filled.
Movement::Posts solidPostsOf(const eacp::Vector<World::Tile>& tiles,
                             const eacp::Vector<Bridges::Bridge>& bridges = {},
                             const eacp::Vector<World::Ring>& streetWalls = {});
} // namespace blendiny::City
