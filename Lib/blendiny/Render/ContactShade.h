#pragma once

#include "SceneSurface.h"

#include <EACPModelsBlocks/Program/ComposedProgram.h>

namespace blendiny::Render
{
// The shade where surfaces meet, and the light they send back into it, from a
// ContactPass. A member of any ComposedProgram: visit it from reflectMembers(), set
// it before drawing and call the rest from define().
struct ContactShade
{
    // In metres along the view axis.
    static constexpr auto farthestShade = 2000.f;

    // From 1 near the eye down to 0 where only the broad shade is left.
    static eacp::GPU::Float nearShare(const eacp::GPU::Float& depth);

    void visit(eacp::GPU::ShaderVisitor& visitor);

    // The size of the scene. Must outlive the frame.
    void set(const eacp::GPU::Texture& contactsOfScene);

    // Averages 4 x 4 pixels of one surface. The others are those of the pixel in
    // `surface`.
    eacp::GPU::Float3 fallOn(EACPModels::Blocks::ComposedProgram& program,
                             const eacp::GPU::Float3& radiance,
                             const SceneSurface& surface,
                             const eacp::GPU::Float2& pixel,
                             const eacp::GPU::Float3& position,
                             const SurfaceFacing& facing) const;

    // The light that comes back, and in alpha the exponent of the light lost.
    eacp::GPU::Uniform<eacp::GPU::Texture2D> contacts;

private:
    eacp::GPU::Float4 smoothedAt(EACPModels::Blocks::ComposedProgram& program,
                                 const SceneSurface& surface,
                                 const eacp::GPU::Float2& pixel,
                                 const eacp::GPU::Float3& position,
                                 const SurfaceFacing& facing) const;
};
} // namespace blendiny::Render
