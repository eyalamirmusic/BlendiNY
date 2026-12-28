#include "Common.h"

#include <blendiny/Landmarks/Landmarks.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>

namespace WalkersAtTheMuseumTests
{
using namespace nano;
using namespace blendiny;

constexpr auto museumBin = 1083810;
constexpr auto bodyRadius = 0.2f;

auto tMuseum = test("WalkersAtTheMuseum/nobodyWalksThroughItOrItsSteps") = []
{
    constexpr auto radius = 200.0;
    constexpr auto numSeconds = 600;

    auto& museum = *Landmarks::findLandmark(museumBin);
    auto centre = museum.frame.centre;
    auto walls = city()->getWorld().getFootprints().buildingsNear(centre, 200.f);
    walls.eraseIf([](const Movement::Footprint* footprint)
                  { return footprint->bin != museumBin; });
    check(walls.size() == museum.streetWalls.size());

    auto isTouching = [&](World::PointXZ point)
    {
        return std::ranges::any_of(
            walls,
            [&](const Movement::Footprint* wall)
            {
                for (auto x: {-bodyRadius, 0.f, bodyRadius})
                    for (auto z: {-bodyRadius, 0.f, bodyRadius})
                        if (wall->contains({point.x + x, point.z + z}))
                            return true;

                return false;
            });
    };

    auto numSeen = 0;
    auto numTouching = 0;

    for (auto second = 0; second < numSeconds; ++second)
        for (auto& [walker, pose]:
             city()->getSidewalks().walkersNear(centre, radius, second))
        {
            ++numSeen;
            numTouching += isTouching(pose.position);
        }

    check(numSeen > 1000);
    check(numTouching == 0);
};
} // namespace WalkersAtTheMuseumTests
