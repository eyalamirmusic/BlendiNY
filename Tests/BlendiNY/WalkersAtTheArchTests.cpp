#include "Common.h"

#include <blendiny/Landmarks/Landmarks.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace WalkersAtTheArchTests
{
using namespace nano;
using namespace blendiny;
using World::PointXZ;

constexpr auto archBin = 1088400;
constexpr auto bodyRadius = 0.2f;

float metresToEdge(PointXZ point, PointXZ from, PointXZ to)
{
    auto x = to.x - from.x;
    auto z = to.z - from.z;
    auto along = ((point.x - from.x) * x + (point.z - from.z) * z) / (x * x + z * z);
    along = std::clamp(along, 0.f, 1.f);

    return std::hypot(point.x - from.x - x * along, point.z - from.z - z * along);
}

float metresToPier(PointXZ point, const Movement::Footprint& pier)
{
    if (pier.contains(point))
        return 0.f;

    auto nearest = std::numeric_limits<float>::max();

    for (auto index = 0; index < pier.outline.size(); ++index)
        nearest =
            std::min(nearest,
                     metresToEdge(point,
                                  pier.outline[index],
                                  pier.outline[(index + 1) % pier.outline.size()]));

    return nearest;
}

auto tPiers = test("WalkersAtTheArch/nobodyWalksThroughAPier") = []
{
    constexpr auto radius = 60.0;
    constexpr auto numSeconds = 600;

    auto centre = Landmarks::findLandmark(archBin)->frame.centre;
    auto piers = city()->getWorld().getFootprints().buildingsNear(centre, 10.f);
    piers.eraseIf([](const Movement::Footprint* footprint)
                  { return footprint->bin != archBin; });
    check(piers.size() == 2);

    auto numSeen = 0;
    auto nearest = std::numeric_limits<float>::max();

    for (auto half = 0; half < 2 * numSeconds; ++half)
        for (auto& [walker, pose]:
             city()->getSidewalks().walkersNear(centre, radius, half * 0.5))
        {
            ++numSeen;

            for (auto* pier: piers)
                nearest = std::min(nearest, metresToPier(pose.position, *pier));
        }

    eacp::LOG("people near the arch: ", numSeen, ", nearest: ", nearest);
    check(numSeen > 0);
    check(nearest > bodyRadius);
};
} // namespace WalkersAtTheArchTests
