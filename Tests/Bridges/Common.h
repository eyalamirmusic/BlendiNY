#pragma once

#include <blendiny/Bridges/Bridges.h>

#include <NanoTest/NanoTest.h>

#include <cmath>

namespace BridgeTestTools
{
using namespace nano;
using namespace blendiny;
using Bridges::Bridge;
using Bridges::Vec3;

inline const World::Terrain& manhattan()
{
    static const auto terrain = World::Terrain::embedded();
    return terrain;
}

inline const eacp::Vector<Bridge>& bridges()
{
    static const auto all = Bridges::allBridges(manhattan());
    return all;
}

struct BridgePlace
{
    float station = 0.f;
    float offset = 0.f;
};

inline BridgePlace placeOn(const Bridge& bridge, World::PointXZ point)
{
    auto [centre, turn] = bridge.frame;
    auto x = point.x - centre.x;
    auto z = point.z - centre.z;

    return {bridge.middle - (x * std::sin(turn) + z * std::cos(turn)),
            x * std::cos(turn) - z * std::sin(turn)};
}
} // namespace BridgeTestTools
