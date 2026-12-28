#include "Landmarks.h"

#include "LandmarkEntries.h"

#include <map>

namespace blendiny::Landmarks
{
namespace
{
using LandmarksByBin = std::map<int, const Landmark*>;

LandmarksByBin landmarksByBin()
{
    auto byBin = LandmarksByBin {};

    for (auto& landmark: allLandmarks())
        for (auto bin: landmark.bins)
            byBin.emplace(bin, &landmark);

    return byBin;
}
} // namespace

eacp::Span<const Landmark> allLandmarks()
{
    static const auto landmarks = []
    {
        auto all = boxTowers();
        all.add(fortWood());
        all.addFrom(setbackTowers());
        all.add(bridgemarket());
        all.add(
            {bryantCourt(), chrysler(), empireState(), oneWorldTrade(), flatiron()});
        all.add(grandCentral());
        all.add(metropolitanMuseum());
        all.add(stPatrick());
        all.add(washingtonArch());
        all.add(woolworth());
        all.add(madisonSquareGarden());
        all.add(farley());
        all.add(pennTwo());
        return all;
    }();

    return {landmarks.data(), landmarks.size()};
}

const Landmark* findLandmark(int bin)
{
    static const auto byBin = landmarksByBin();
    auto found = byBin.find(bin);

    return found != byBin.end() ? found->second : nullptr;
}

void correctSizes(eacp::Vector<World::Building>& buildings)
{
    for (auto& building: buildings)
    {
        auto* landmark = findLandmark(building.bin);

        if (!landmark || !landmark->correctedSize)
            continue;

        building.height = landmark->correctedSize->height;
        building.floors = landmark->correctedSize->floors;
    }
}

void openStreetLevel(eacp::Vector<World::Building>& buildings)
{
    auto kept = eacp::Vector<World::Building> {};

    for (auto& building: buildings)
    {
        auto* landmark = findLandmark(building.bin);

        if (!landmark || landmark->streetWalls.empty())
        {
            kept.add(std::move(building));
            continue;
        }

        if (building.bin != landmark->bins.front())
            continue;

        for (auto& ring: landmark->streetWalls)
        {
            auto& walls = kept.create();
            walls.bin = building.bin;
            walls.height = building.height;
            walls.floors = building.floors;

            for (auto point: ring)
                walls.outline.add(landmark->frame.toWorld(point));
        }
    }

    buildings = std::move(kept);
}
} // namespace blendiny::Landmarks
