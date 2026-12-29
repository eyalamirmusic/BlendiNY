#pragma once

#include <blendiny/World/Tile.h>

#include <array>

namespace blendiny::Shapes
{
// The roads of one tile with cobbles or those without, relative to its origin.
class RoadwayMap
{
public:
    RoadwayMap(const World::Tile& tile, bool ofCobbles);

    bool contains(World::PointXZ point) const;

private:
    using Triangle = std::array<World::PointXZ, 3>;

    static int cellIndexOf(float position);
    static bool isInside(const Triangle& corners, World::PointXZ point);

    void add(const World::GroundLayer& layer);
    void add(const Triangle& triangle);

    eacp::Vector<Triangle> triangles;
    eacp::Vector<eacp::Vector<int>> cells;
};
} // namespace blendiny::Shapes
