#pragma once

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
using eacp::Maths::Vec3;

// What the effects of the lens are built from.

eacp::GPU::Float3 scaled(const Vec3& colour, const eacp::GPU::Float& amount);

eacp::GPU::Float3
    blended(const Vec3& from, const Vec3& to, const eacp::GPU::Float& amount);

// Rises smoothly from 0 at `start` to 1 at `end`.
eacp::GPU::Float between(float start, float end, const eacp::GPU::Float& value);

// Falls smoothly from 1 at `start` to 0 at `end`.
eacp::GPU::Float outside(float start, float end, const eacp::GPU::Float& value);

// Full from a car's hood to a few blocks away. In metres along the view axis.
eacp::GPU::Float streetShare(const eacp::GPU::Float& depth);
} // namespace blendiny::Render
