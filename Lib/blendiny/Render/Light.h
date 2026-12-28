#pragma once

#include <eacp/Core/Maths/Maths.h>

namespace blendiny::Render
{
using eacp::Maths::Vec3;

// Sun, sky and air at one place. Colours are linear Rec. 709.
struct Light
{
    // Where the light was made for.
    Vec3 eye;

    // From 0 near the ground to 1 above the rooftops.
    float aloft = 0.f;

    // Unit length.
    Vec3 towardsSun;

    Vec3 sunColour;
    float sunIntensity = 0.f;

    // How much of LightUniforms::sunHighlight() is seen, from 0 to 1.
    float highlightStrength = 1.f;

    Vec3 skyColour;
    Vec3 groundColour;
    float hemisphereIntensity = 0.f;

    // Of the sky dome.
    Vec3 horizon;
    Vec3 zenith;

    // How many times the horizon's share halves from the horizon to straight up.
    float horizonHalvings = 0.f;

    Vec3 fogColour;

    // Per metre along the view axis: at depth d the share of fog is
    // 1 - exp(-(fogDensity * d)^2).
    float fogDensity = 0.f;

    // Surfaces fade into the sky between these, in metres from the eye.
    float horizonFadeStart = 0.f;
    float horizonFadeEnd = 0.f;
};

// A clear afternoon at 14:30. The height is the eye's, in metres, above the
// terrain below it.
Light lightAt(const Vec3& eye, float heightAboveGround);
} // namespace blendiny::Render
