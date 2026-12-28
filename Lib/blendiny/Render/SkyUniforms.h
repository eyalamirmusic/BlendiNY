#pragma once

#include "Light.h"

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
// The sky as a member of any ShaderProgram, used like LightUniforms, which
// contains one. Everything is linear radiance.
struct SkyUniforms
{
    void visit(eacp::GPU::ShaderVisitor& visitor);
    void set(const Light& light);

    // The cloudless sky: airTowards() and glowTowards(), without the sun's disc.
    eacp::GPU::Float3 radianceTowards(const eacp::GPU::Float3& unitRay) const;

    // Clouds go between these two: they cover the air and dim the glow.
    eacp::GPU::Float3 airTowards(const eacp::GPU::Float3& unitRay) const;
    eacp::GPU::Float3 glowTowards(const eacp::GPU::Float3& unitRay) const;

    eacp::GPU::Uniform<eacp::GPU::Float3> towardsSun;
    eacp::GPU::Uniform<eacp::GPU::Float3> horizon;
    eacp::GPU::Uniform<eacp::GPU::Float3> zenith;
    eacp::GPU::Uniform<eacp::GPU::Float3> fogColour;
    eacp::GPU::Uniform<eacp::GPU::Float> horizonHalvings;

private:
    eacp::GPU::Float facingSun(const eacp::GPU::Float3& unitRay) const;
};
} // namespace blendiny::Render
