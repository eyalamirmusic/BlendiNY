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

World::Ring inWorld(const World::Ring& local, const Frame& frame)
{
    auto ring = World::Ring {};

    for (auto point: local)
        ring.add(frame.toWorld(point));

    return ring;
}
} // namespace

eacp::Span<const Landmark> allLandmarks()
{
    static const auto landmarks = []
    {
        auto all = boxTowers();
        all.add(fortWood());
        all.addFrom(setbackTowers());
        all.addFrom(cityHallKiosks());
        all.add(bridgemarket());
        all.add(
            {bryantCourt(), chrysler(), empireState(), oneWorldTrade(), flatiron()});
        all.add(grandCentral());
        all.add(guggenheim());
        all.add(metropolitanMuseum());
        all.add(naturalHistoryMuseum());
        all.add(publicLibrary());
        all.addFrom(radioCity());
        all.add(rockefellerGardens());
        all.add(stPatrick());
        all.add(oneTimesSquare());
        all.add(twoTimesSquare());
        all.add(ticketBooth());
        all.addFrom(timesSquareSigns());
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

void openStreetLevel(eacp::Vector<World::Building>& buildings,
                     LandmarkFinder landmarkWith)
{
    auto kept = eacp::Vector<World::Building> {};

    for (auto& building: buildings)
    {
        auto* landmark = landmarkWith(building.bin);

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
            walls.outline = inWorld(ring, landmark->frame);
            walls.blocksRoads = true;
        }
    }

    buildings = std::move(kept);
}

eacp::Vector<World::Ring> allStreetWalls()
{
    auto walls = eacp::Vector<World::Ring> {};

    for (auto& landmark: allLandmarks())
        for (auto& ring: landmark.streetWalls)
            walls.add(inWorld(ring, landmark.frame));

    return walls;
}
} // namespace blendiny::Landmarks
