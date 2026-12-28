#pragma once

#include <blendiny/Render/TreeRenderer.h>
#include <blendiny/Shapes/TreeShapes.h>

namespace blendiny::City
{
// One per World::CrownForm, in its order, as Shapes::TreeInstance counts them.
eacp::Vector<Render::TreeForm> treeForms();

// A tile for TreeRenderer::setTiles(). Refers to `trees`.
std::span<const std::byte>
    treeTileOf(const eacp::Vector<Shapes::TreeInstance>& trees);
} // namespace blendiny::City
