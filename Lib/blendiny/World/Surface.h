#pragma once

namespace blendiny::World
{
// The values are Blendi's surface codes. Land is the ground under building lots,
// and Flags is concrete sidewalk.
enum class Surface
{
    Asphalt = 0,
    Flags = 1,
    Land = 2,
    Park = 3,
    Trail = 4,
    Stone = 5,
    Water = 6,
    Playing = 7,
    Turf = 8,
    Sand = 9,
    Rail = 10,
    Curb = 11
};

// Throws std::runtime_error for an unknown code.
Surface surfaceFromCode(int code);
} // namespace blendiny::World
