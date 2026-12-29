#pragma once

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
// What the light needs to know about a place on the ground. Linear light.
struct GroundFinish
{
    eacp::GPU::Float3 albedo;
    eacp::GPU::Float3 unitNormal;
    eacp::GPU::Float roughness;

    // From 0 to 1: the share of the light that it mirrors in the colour of its albedo.
    eacp::GPU::Float metalness;
};
} // namespace blendiny::Render
