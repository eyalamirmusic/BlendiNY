#include "Rings.h"

namespace blendiny::Shapes
{
// Measured from the first point: city coordinates squared would swamp the area
// of a small ring.
double twiceSignedArea(const World::Ring& ring)
{
    auto area = 0.0;

    for (auto index = 1; index + 1 < ring.size(); ++index)
    {
        auto x1 = (double) ring[index].x - ring[0].x;
        auto z1 = (double) ring[index].z - ring[0].z;
        auto x2 = (double) ring[index + 1].x - ring[0].x;
        auto z2 = (double) ring[index + 1].z - ring[0].z;
        area += x1 * z2 - x2 * z1;
    }

    return area;
}

bool isInside(const World::Ring& ring, World::PointXZ point)
{
    auto inside = false;

    for (auto index = 0; index < ring.size(); ++index)
    {
        auto from = ring[index];
        auto to = ring[(index + 1) % ring.size()];

        if ((from.z > point.z) == (to.z > point.z))
            continue;

        auto alongEdge = (point.z - from.z) / (to.z - from.z);

        if (point.x - from.x < (to.x - from.x) * alongEdge)
            inside = !inside;
    }

    return inside;
}
} // namespace blendiny::Shapes
