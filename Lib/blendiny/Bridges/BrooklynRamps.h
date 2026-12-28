#pragma once

#include "Bridge.h"

#include <blendiny/World/Terrain.h>

#include <string>

namespace blendiny::Bridges
{
// A place on a ramp's middle line.
struct BrooklynRampRow
{
    // The offset and the station of a point as far to the right of the middle line.
    BridgePoint aside(float metres) const;

    // Counts the surveyed points from the ramp's first one.
    float node = 0.f;

    float offset = 0.f;
    float station = 0.f;
    float height = 0.f;
    float halfWidth = 0.f;

    // As a deck station's.
    float heading = 0.f;
};

enum class BrooklynRampKind
{
    Road,
    CycleLane
};

struct BrooklynRamp
{
    // The end where it meets the street.
    const BrooklynRampRow& streetEnd() const;
    const BrooklynRampRow& bridgeEnd() const;

    std::string name;
    BrooklynRampKind kind = BrooklynRampKind::Road;

    // Whether the first row is on the street and the last one at the bridge.
    bool climbs = true;

    // Its walls end here, before the street's traffic lanes.
    float lastWalledNode = 1000.f;

    // Of its columns.
    eacp::Vector<float> columnNodes {};

    eacp::Vector<BrooklynRampRow> rows {};
};

// Those that join the road at one end and a street at the other. The two that lead to
// the FDR Drive are missing.
eacp::Vector<BrooklynRamp> brooklynRamps(const RoadLine& road);

// Metres above sea level of the asphalt around the bridge's Manhattan end.
float brooklynStreetAt(const World::Terrain& terrain, World::PointXZ point);

// Below this height above the street, ramps and the road stand on solid walls.
constexpr auto brooklynSolidRise = 2.6f;

// Where the road's own solid walls end.
constexpr auto brooklynAbutmentEnd = 78.f;

// All of these need a bridge that is cut into pieces already.
void addBrooklynRamps(Bridge& bridge, const World::Terrain& terrain);
void addBrooklynPlaza(Bridge& bridge);
} // namespace blendiny::Bridges
