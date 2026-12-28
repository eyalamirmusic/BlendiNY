#pragma once

#include <blendiny/World/Points.h>

#include <cstdint>

namespace blendiny::Shapes
{
// Three indices per triangle, into the outline's points followed by each hole's
// in order. Rings may be wound either way; every triangle faces up (+y).
eacp::Vector<std::uint32_t> triangulate(const World::Ring& outline,
                                        const eacp::Vector<World::Ring>& holes);
} // namespace blendiny::Shapes
