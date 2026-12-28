#pragma once

#include <blendiny/Landmarks/Landmark.h>
#include <blendiny/Landmarks/ThinBar.h>
#include <blendiny/Render/Rod.h>
#include <blendiny/World/Terrain.h>

#include <span>

namespace blendiny::City
{
// The heights of the bars are above `base`, itself in metres above sea level.
eacp::Vector<Render::Rod> rodsOf(std::span<const Landmarks::ThinBar> bars,
                                 const Landmarks::Frame& frame,
                                 float base = 0.f);

// The landmark's thin bars, where its solids are.
eacp::Vector<Render::Rod> rodsOf(const Landmarks::Landmark& landmark,
                                 const World::Terrain& terrain);
} // namespace blendiny::City
