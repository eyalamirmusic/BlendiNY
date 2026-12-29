#pragma once

#include "GroundNoiseTaps.h"
#include "GroundScans.h"
#include "RoadCut.h"

namespace blendiny::Render
{
// Asphalt, or the iron in it.
struct RoadSurface
{
    // Linear.
    eacp::GPU::Float3 tint;
    eacp::GPU::Float roughness;

    // As in WornAsphalt.
    eacp::GPU::Float reliefShare;
    eacp::GPU::Float2 tilt;
    eacp::GPU::Float metalness;
};

// The iron covers in the asphalt outside SoHo as a member of any ComposedProgram: visit
// it from reflectMembers(). Bind it with ShaderProgram::bindTextures(). Its address must
// not change.
class RoadCovers
{
public:
    // Metres from a cover's middle, along either axis of the grid, to where its patch
    // of asphalt ends and the utility's marks around some of them.
    static eacp::GPU::Float reachOf(const RoadCut& cut);

    // ScanFootprint::average from which on covers have faded out.
    static constexpr auto largestPixel = 0.169f;

    RoadCovers();

    void visit(eacp::GPU::ShaderVisitor& visitor);

    // The textures must outlive every later draw. Until then, and with textures that
    // are not valid, there are no covers.
    void show(const GroundTextures& textures);

    // For the fragment stage, where the cell of `cut` has a cover. `sampler` is that of
    // the GroundTextures.
    RoadSurface laidInto(const RoadSurface& road,
                         const RoadCut& cut,
                         const eacp::GPU::SamplerBinding& sampler,
                         const GroundNoiseTaps& taps,
                         const ScannedPlace& place) const;

private:
    eacp::GPU::Float3 markedRoad(const eacp::GPU::Float3& road,
                                 const RoadCut& cut,
                                 const eacp::GPU::SamplerBinding& sampler,
                                 const GroundNoiseTaps& taps,
                                 const ScannedPlace& place) const;

    eacp::GPU::Uniform<eacp::GPU::Float> isShown;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> castings;
    eacp::GPU::Texture blank;
};
} // namespace blendiny::Render
