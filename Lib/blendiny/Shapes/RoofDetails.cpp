#include "RoofDetails.h"

#include <algorithm>
#include <array>

namespace blendiny::Shapes
{
namespace
{
// The limits and colours are from city/roofs.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto lowestDetailedBuilding = 3.2f;
constexpr auto sameRoofTolerance = 0.02f;

constexpr auto parapetTones = std::array {SrgbColour {0xa8, 0xa2, 0x99},
                                          SrgbColour {0x91, 0x91, 0x90},
                                          SrgbColour {0x8d, 0x7c, 0x70},
                                          SrgbColour {0xc1, 0xb8, 0xa7}};

eacp::Vector<const Prism*> tallerThan(const Prism& roof,
                                      const eacp::Vector<Prism>& prisms)
{
    constexpr auto smallestStep = 0.01f;
    auto taller = eacp::Vector<const Prism*> {};

    for (auto& prism: prisms)
        if (prism.top > roof.top + smallestStep)
            taller.add(&prism);

    return taller;
}

float highestRoofOf(const eacp::Vector<Prism>& prisms)
{
    return std::ranges::max_element(prisms, {}, &Prism::top)->top;
}

struct TankRoof
{
    const Prism* prism = nullptr;
    RoofFrame frame;
};

eacp::Vector<TankRoof> tankRoofsOf(const RoofedBuilding& building)
{
    auto highest = highestRoofOf(building.prisms) - sameRoofTolerance;
    auto roofs = eacp::Vector<TankRoof> {};

    for (auto& prism: building.prisms)
        if (auto frame = RoofFrame::of(prism, roofSeedOf(building.bin)))
            roofs.add({&prism, *frame});

    auto isBetter = [&](const TankRoof& a, const TankRoof& b)
    {
        auto isHighestA = a.prism->top >= highest;
        auto isHighestB = b.prism->top >= highest;

        if (isHighestA != isHighestB)
            return isHighestA;

        return a.frame.area() > b.frame.area();
    };

    std::ranges::stable_sort(roofs, isBetter);
    return roofs;
}

void addParapets(eacp::Vector<RoofParapet>& parapets, const RoofedBuilding& building)
{
    auto seed = roofSeedOf(building.bin);
    auto colour = parapetTones[seed % parapetTones.size()];
    auto height = parapetHeightOf(building.type);

    for (auto& prism: building.prisms)
        if (RoofFrame::of(prism, seed))
            for (auto& parapet:
                 parapetsOf(prism, tallerThan(prism, building.prisms)))
                parapets.add({parapet, prism.top, height, colour});
}
} // namespace

int numVisibleTanksOf(const RoofedBuilding& building)
{
    constexpr auto lowestWithTank = 14.f;
    constexpr auto highestWithTank = 154.f;
    constexpr auto lastOfficeYearWithTank = 1975;
    constexpr auto midCenturyOffice = 6;
    constexpr auto curtainWall = 7;
    constexpr auto mostDrawn = 2;

    auto isModern = building.type == curtainWall
                    || (building.type == midCenturyOffice
                        && building.yearBuilt > lastOfficeYearWithTank);

    if (isModern || building.height < lowestWithTank
        || building.height >= highestWithTank)
        return 0;

    return std::min(building.numListedTanks, mostDrawn);
}

eacp::Vector<WaterTank> waterTanksOf(const RoofedBuilding& building,
                                     const eacp::Vector<RoofedBuilding>& neighbours)
{
    auto numTanks = numVisibleTanksOf(building);

    if (numTanks == 0 || building.prisms.empty())
        return {};

    for (auto& [prism, frame]: tankRoofsOf(building))
    {
        for (auto* taller: tallerThan(*prism, building.prisms))
            frame.block(taller->outline);

        for (auto& neighbour: neighbours)
            if (neighbour.bin != building.bin)
                for (auto* taller: tallerThan(*prism, neighbour.prisms))
                    frame.block(taller->outline);

        auto tanks = placeWaterTanks(frame, prism->top, building.bin, numTanks);

        if (!tanks.empty())
            return tanks;
    }

    return {};
}

RoofDetails roofDetailsOf(const eacp::Vector<RoofedBuilding>& buildings)
{
    auto details = RoofDetails {};

    for (auto& building: buildings)
    {
        if (building.height < lowestDetailedBuilding)
            continue;

        addParapets(details.parapets, building);

        for (auto& tank: waterTanksOf(building, buildings))
            addWaterTank(details.waterTanks, tank, building.bin);
    }

    return details;
}
} // namespace blendiny::Shapes
