#pragma once

#include "Bridge.h"

#include <blendiny/World/Terrain.h>

namespace blendiny::Bridges
{
constexpr auto masonry = SrgbColour {0x9b, 0x92, 0x86};
constexpr auto masonryLip = SrgbColour {0xbb, 0xb2, 0xa2};
constexpr auto masonryPlinth = SrgbColour {0x51, 0x4f, 0x49};

// Two columns under a cap beam, at offsets fitted to the streets below.
struct ApproachBent
{
    float station = 0.f;
    float left = 0.f;
    float right = 0.f;
};

struct BentPlan
{
    eacp::Vector<ApproachBent> approach;

    // Metres across the bridge.
    float approachCapWidth = 0.f;

    // From a column to the end of its cap, and whether another goes to the middle.
    float braceReach = 0.f;
    bool hasInnerBraces = false;

    // Along the axis, beyond the far anchorage.
    float farSpacing = 0.f;
};

struct PierSize
{
    // Along the axis, and across it.
    float length = 0.f;
    float width = 0.f;

    // Above sea level. The foot is under water.
    float top = 0.f;
};

// All of these need a bridge that is cut into pieces already.
void addBents(Bridge& bridge, const BentPlan& plan, const World::Terrain& terrain);

// A stone block with a plinth and a lip, and its footprint. The footprint includes the
// plinth where the ground leaves it bare.
void addPier(Bridge& bridge,
             float station,
             const PierSize& size,
             const World::Terrain& terrain);

// The stone blocks that close the bridge's two ends. One that the ground covers has no
// footprint.
void addAbutments(Bridge& bridge, const World::Terrain& terrain);

// Stone, with its middle at the offset and the height, and its size across, up and
// along the bridge.
void addStone(Bridge& bridge,
              float station,
              float offset,
              float height,
              const Vec3& size,
              SrgbColour colour = masonry);
} // namespace blendiny::Bridges
