#pragma once

#include "GroundScans.h"
#include "SlabJoints.h"

namespace blendiny::Render
{
// Metres along each side of a concrete slab of a sidewalk.
constexpr auto flagsSize = 1.524f;

// Dirt along the joints and flattened gum on a concrete sidewalk, as far from a kerb
// and from shops.
struct SidewalkStains
{
    // `slab` is the noise of the slab, even where slabs are too small to tell apart.
    // `joints` are those around it.
    SidewalkStains(const eacp::GPU::Texture2D& noise,
                   const GroundNoiseTaps& taps,
                   const ScannedPlace& place,
                   const eacp::GPU::Float4& slab,
                   const SlabJoints& joints);

    // Lays the gum over the linear colour of the sidewalk.
    eacp::GPU::Float3 withGum(const eacp::GPU::Float3& sidewalk) const;

    // How much smoother than bare concrete.
    eacp::GPU::Float smoothness() const;

    // From 0 to 1: moisture that stays beside a joint.
    eacp::GPU::Float dampEdge;

    // A factor for the colour that averages 1.
    eacp::GPU::Float wornShade;

    // From 0 to 1, and its linear colour.
    eacp::GPU::Float gum;
    eacp::GPU::Float3 gumColour;

    // Light to add around the gum.
    eacp::GPU::Float gumRim;
};
} // namespace blendiny::Render
