#pragma once

#include <array>

// What the shaders of the ground read and compute, worked out on the CPU.
namespace GroundNoiseReference
{
using Four = std::array<double, 4>;

// One texel of the noise, from 0 to 1. Repeats.
Four texelAt(double x, double y);

// Blended between texels, whose middles lie at halves.
Four noiseAt(double x, double y);

double lerped(double from, double to, double share);
double smooth(double start, double end, double value);

// groundLineAt() where a pixel is as small as it gets.
double line(double distance, double halfWidth);
} // namespace GroundNoiseReference
