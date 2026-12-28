#pragma once

#include "BakedLight.h"

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
// The light that sunlit walls send to the surfaces around them. A member of any
// ShaderProgram: visit it from reflectMembers(), set it before drawing and call the
// rest from define().
struct BouncedLight
{
    void visit(eacp::GPU::ShaderVisitor& visitor);

    // Heights in place of bounced light give none, if they are all 0.
    void set(const BakedMapTexture& mapToUse);

    // Linear, for a surface in the world whose normal is of unit length. None
    // outside the map, and none high above the streets.
    eacp::GPU::Float3 arrivingAt(const eacp::GPU::Float3& position,
                                 const eacp::GPU::Float3& normal) const;

    eacp::GPU::Uniform<eacp::GPU::Texture2D> map;
    eacp::GPU::Uniform<eacp::GPU::SamplerBinding> mapSampler;
    eacp::GPU::Uniform<eacp::GPU::Float2> mapOrigin;
    eacp::GPU::Uniform<eacp::GPU::Float2> mapExtent;
    eacp::GPU::Uniform<eacp::GPU::Float> scale;
};
} // namespace blendiny::Render
