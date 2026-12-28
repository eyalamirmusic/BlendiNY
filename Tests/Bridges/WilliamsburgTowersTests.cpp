#include "Common.h"

#include <blendiny/Landmarks/SolidShapes.h>

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <array>
#include <variant>

namespace WilliamsburgTowersTests
{
using namespace BridgeTestTools;
using eacp::LOG;

const Bridge& williamsburg()
{
    return bridges()[0];
}

std::array<float, 2> towers()
{
    return {williamsburg().ends.nearTower, williamsburg().ends.farTower};
}

struct SurfacePoint
{
    BridgePlace place;
    float height = 0.f;
};

// Points no more than 25 cm apart along every edge of all that is not a deck, a path or
// a kerb.
template <typename Visit>
void forEachPointOfTheStructure(const Visit& visit)
{
    constexpr auto step = 0.25f;
    auto& bridge = williamsburg();
    auto structure = eacp::Vector<Bridges::Solid> {};
    auto mesh = Shapes::RoofDetailMesh {};

    for (auto& piece: bridge.pieces)
        for (auto& solid: piece.solids)
            if (!std::holds_alternative<Landmarks::Deck>(solid.shape))
                structure.add(solid);

    Landmarks::addSolids(mesh, structure, bridge.frame);

    for (auto first = 0; first < mesh.indices.size(); first += 3)
        for (auto side = 0; side < 3; ++side)
        {
            auto from = mesh.vertices[(int) mesh.indices[first + side]].position;
            auto to =
                mesh.vertices[(int) mesh.indices[first + (side + 1) % 3]].position;
            auto edge = to - from;
            auto numSteps = (int) std::ceil(std::sqrt(dot(edge, edge)) / step) + 1;

            for (auto index = 0; index <= numSteps; ++index)
            {
                auto point = from + edge * ((float) index / (float) numSteps);
                visit(SurfacePoint {placeOn(bridge, {point.x, point.z}), point.y});
            }
        }
}

bool isAtATower(float station)
{
    return std::ranges::any_of(
        towers(), [&](float tower) { return std::abs(station - tower) < 15.f; });
}

auto tTops = test("WilliamsburgTowers/theirTopsAreAt94Point6Metres") = []
{
    auto tops = std::array {0.f, 0.f};

    forEachPointOfTheStructure(
        [&](const SurfacePoint& point)
        {
            for (auto index = std::size_t {}; index < tops.size(); ++index)
                if (std::abs(point.place.station - towers()[index]) < 15.f)
                    tops[index] = std::max(tops[index], point.height);
        });

    LOG("Williamsburg's towers reach ", tops[0], " and ", tops[1], " m");

    for (auto top: tops)
        check(std::abs(top - 94.6f) < 0.01f);
};

auto tRoadway = test("WilliamsburgTowers/theRoadwayAndThePathsPassClearThrough") = []
{
    constexpr auto insideTheLegs = 9.5f;
    constexpr auto outsideTheLegs = 11.8f;
    constexpr auto insideTheKerb = 17.f;
    constexpr auto aboveThePaths = 6.55f + 2.5f;
    auto numInTheWay = 0;

    forEachPointOfTheStructure(
        [&](const SurfacePoint& point)
        {
            auto [station, offset] = point.place;
            auto across = std::abs(offset);
            auto above = point.height - williamsburg().road.heightAt(station);
            auto isOverARoad =
                across < insideTheLegs
                || (across > outsideTheLegs && across < insideTheKerb);

            numInTheWay += isAtATower(station) && isOverARoad && above > 0.02f
                           && above < aboveThePaths;
        });

    check(numInTheWay == 0);
};

auto tBents = test("WilliamsburgTowers/theSideBentsStayBelowTheRoad") = []
{
    auto& [nearAnchorage, nearTower, farTower, farAnchorage] = williamsburg().ends;
    constexpr auto lowestLampHead = 8.f;
    auto highest = -100.f;

    forEachPointOfTheStructure(
        [&](const SurfacePoint& point)
        {
            auto station = point.place.station;
            auto above = point.height - williamsburg().road.heightAt(station);
            auto isAtASideSpan =
                (station > nearAnchorage + 20.f && station < nearTower - 15.f)
                || (station > farTower + 15.f && station < farAnchorage - 20.f);

            if (isAtASideSpan && above < lowestLampHead)
                highest = std::max(highest, above);
        });

    LOG("The side bents end ", -highest, " m below the road");
    check(highest < 0.f && highest > -1.f);
};
} // namespace WilliamsburgTowersTests
