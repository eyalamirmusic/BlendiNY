#pragma once

#include <eacp/GPU/GPU.h>

#include <cstdint>

namespace blendiny::Render
{
// Weathered brickwork in running bond, which repeats. Red is each brick's tone and
// green the mortar, 1 deepest in the joint. Blue is coarse and alpha fine
// weathering, both around .5.
constexpr auto wallFieldSize = 512;
constexpr auto wallFieldBricks = 24;
constexpr auto wallFieldCourses = 64;

// Metres of wall that one repeat covers.
struct WallFieldRepeat
{
    float along = 0.f;
    float up = 0.f;
};

// Bricks at their real size, for every channel.
constexpr auto wallFieldMasonry = WallFieldRepeat {4.944f, 4.352f};

// Large stains, for blue and alpha.
constexpr auto wallFieldPatina = WallFieldRepeat {18.42f, 27.11f};

// Rain streaks, for alpha.
constexpr auto wallFieldStreak = WallFieldRepeat {2.39f, 18.33f};

// RGBA8 texels, row by row from the foot of the wall: the same on every run.
eacp::Vector<std::uint8_t> wallFieldBytes();

// Linear, with mipmaps. Main thread only.
eacp::GPU::Texture makeWallField();

// Repeating, trilinear and anisotropic. Main thread only.
eacp::GPU::Sampler makeWallFieldSampler();
} // namespace blendiny::Render
