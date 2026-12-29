#pragma once

#include "LightUniforms.h"

namespace blendiny::Render
{
// What a smooth part of a car mirrors of the street and the sky.
struct CarReflection
{
    CarReflection(const LightUniforms& light,
                  const eacp::GPU::Float3& unitNormal,
                  const eacp::GPU::Float3& position);

    // Of a window that nothing shows through.
    eacp::GPU::Float3 inDarkGlass() const;

    // Linear radiance.
    eacp::GPU::Float3 surroundings;

    // From 0 where the surface faces the eye to 1 where it is seen edge-on.
    eacp::GPU::Float glint;

    // From 0 to 1, how much of what it mirrors is above.
    eacp::GPU::Float upwards;
};
} // namespace blendiny::Render
