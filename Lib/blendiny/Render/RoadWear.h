#pragma once

#include "GroundNoiseTaps.h"
#include "GroundScans.h"
#include "RoadCovers.h"
#include "RoadWearMap.h"

#include <EACPModelsBlocks/Program/ComposedProgram.h>

namespace blendiny::Render
{
struct WornAsphalt
{
    // Of the colour of GroundCover::Asphalt.
    eacp::GPU::Float3 factor;

    eacp::GPU::Float roughness;

    // How much of the scan's relief is left, and what to add to it, along the grid.
    eacp::GPU::Float reliefShare;
    eacp::GPU::Float2 tilt;

    // See GroundFinish.
    eacp::GPU::Float metalness;
};

// Age, tyre tracks, cracks, sealed joints, utility cuts and iron covers of asphalt as a
// member of any ComposedProgram: visit it from reflectMembers(). Bind it with
// ShaderProgram::bindTextures(). Its address must not change.
class RoadWear
{
public:
    RoadWear();

    void visit(eacp::GPU::ShaderVisitor& visitor);

    // The textures must outlive every later draw. Until then, and with textures that
    // are not valid, all roads are of middling age and without tracks and covers.
    void show(const RoadWearTextures& textures);

    // Likewise. Until then there are no covers either.
    void show(const GroundTextures& textures) { covers.show(textures); }

    // For the fragment stage. `world` is along world x and z in metres, and `stones`
    // the scan's factor, which averages 1. `scanSampler` is GroundScans::sampler().
    WornAsphalt wornAsphalt(EACPModels::Blocks::ComposedProgram& program,
                            const eacp::GPU::Texture2D& noise,
                            const eacp::GPU::SamplerBinding& scanSampler,
                            const GroundNoiseTaps& taps,
                            const ScannedPlace& place,
                            const eacp::GPU::Float2& world,
                            const eacp::GPU::Float3& stones) const;

private:
    struct Lane;
    struct TyreMarks;
    struct Traffic;

    eacp::GPU::Float4 pointAt(const eacp::GPU::Float2& point) const;
    eacp::GPU::Float2 ageAndWearAt(const eacp::GPU::Float2& world) const;
    Lane laneAt(const eacp::GPU::Float2& cell, const eacp::GPU::Float2& at) const;
    eacp::GPU::Bool hasCoverIn(const eacp::GPU::Float2& cutCell) const;

    eacp::GPU::Uniform<eacp::GPU::Float> isShown;
    eacp::GPU::Uniform<eacp::GPU::Float2> origin;
    eacp::GPU::Uniform<eacp::GPU::Float2> lastPoint;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> points;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> lanes;
    RoadCovers covers;
    eacp::GPU::Texture blank;
};
} // namespace blendiny::Render
