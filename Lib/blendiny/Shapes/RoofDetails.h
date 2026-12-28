#pragma once

#include "Parapets.h"
#include "WaterTanks.h"

namespace blendiny::Shapes
{
struct RoofedBuilding
{
    int bin = 0;
    float height = 0.f;

    // BuildingLook::type.
    int type = 0;
    int yearBuilt = 0;

    // From World::WaterTankSurvey.
    int numListedTanks = 0;

    eacp::Vector<Prism> prisms;
};

// How many tanks to draw: none on buildings too low, too high or too modern to
// show the ones they are listed with.
int numVisibleTanksOf(const RoofedBuilding& building);

// On the building's highest roof, or else on the largest that has room, and clear
// of its taller parts and of the taller ones among `neighbours`. That may hold the
// building itself.
eacp::Vector<WaterTank> waterTanksOf(const RoofedBuilding& building,
                                     const eacp::Vector<RoofedBuilding>& neighbours);

struct RoofParapet
{
    Parapet shape;

    // Metres above sea level, then above the roof.
    float roofHeight = 0.f;
    float height = 0.f;

    SrgbColour colour;
};

struct RoofDetails
{
    eacp::Vector<RoofParapet> parapets;
    RoofDetailMesh waterTanks;
};

// Parapets around every roof but the smallest, and water tanks.
RoofDetails roofDetailsOf(const eacp::Vector<RoofedBuilding>& buildings);
} // namespace blendiny::Shapes
