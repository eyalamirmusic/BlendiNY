#include <blendiny/Landmarks/LandmarkShape.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Landmarks/SteppedTier.h>
#include <blendiny/Shapes/Rings.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <set>

namespace LandmarksTests
{
using namespace nano;
using namespace blendiny;
using Landmarks::findLandmark;
using Landmarks::LandmarkShape;
using Landmarks::Tier;
using Shapes::Frontage;

constexpr auto bryantCourt = 1090617;
constexpr auto empireState = 1015862;
constexpr auto unknownBin = 1022577;

bool isNear(double a, double b, double tolerance = 0.01)
{
    return std::abs(a - b) < tolerance;
}

int countWindows(const Landmarks::Face& face)
{
    return std::accumulate(face.strips.begin(), face.strips.end(), 0);
}

struct ShapedLandmark
{
    explicit ShapedLandmark(const Landmarks::Landmark& landmark)
        : shape(landmark, terrain)
    {
        shape.addTo(mesh, records, 0);
    }

    World::Terrain terrain = World::Terrain::embedded();
    LandmarkShape shape;
    Shapes::BuildingMesh mesh;
    eacp::Vector<Shapes::WallRecord> records;
};

auto tLookup = test("Landmarks/areFoundByTheirNumber") = []
{
    check(findLandmark(bryantCourt)->name == "120 West 42nd Street");
    check(findLandmark(empireState)->name == "Empire State Building");
    check(findLandmark(unknownBin) == nullptr);
    check(findLandmark(0) == nullptr);
};

auto tBins = test("Landmarks/noTwoReplaceTheSameBuilding") = []
{
    auto bins = std::set<int> {};
    auto numBins = 0;

    for (auto& landmark: Landmarks::allLandmarks())
    {
        check(!landmark.bins.empty());
        numBins += landmark.bins.size();
        bins.insert(landmark.bins.begin(), landmark.bins.end());
    }

    check((int) bins.size() == numBins);
};

auto tSizes = test("Landmarks/onlyAWrongSizeIsCorrected") = []
{
    auto buildings = eacp::Vector<World::Building> {};

    for (auto bin: {bryantCourt, empireState, unknownBin})
    {
        auto& building = buildings.create();
        building.bin = bin;
        building.height = 191.11f;
        building.floors = 54;
    }

    Landmarks::correctSizes(buildings);

    check(buildings[0].height == 25.91f);
    check(buildings[0].floors == 4);

    for (auto index: {1, 2})
    {
        check(buildings[index].height == 191.11f);
        check(buildings[index].floors == 54);
    }
};

auto tWidths = test("Landmarks/stripsAddUpToTheFace") = []
{
    auto widths = Landmarks::stripWidths(45.5f, {2, 1, 1, 2, 1, 1});
    check(widths.size() == 6);
    check(isNear(std::accumulate(widths.begin(), widths.end(), 0.0), 45.5));
    check(isNear(widths[0] / widths[1], 3.45 / 2.45));
    check(isNear(widths[0], widths[3]));

    check(Landmarks::stripWidths(7.f, {}) == eacp::Vector {7.f});
};

auto tStepped = test("Landmarks/aSteppedTierIsClosedAndTheSameOnBothSides") = []
{
    auto tier = Landmarks::steppedTier(
        {5.f, 3.f},
        {{10.f, 16.f, "222"}, {30.f, 23.f, "21"}, {40.f, 21.f, "3"}},
        "1");

    // Round one half: two wings, two steps, the centre, and those again.
    constexpr auto facesPerHalf = 10;
    check(tier.outline.size() == 2 * facesPerHalf);
    check(tier.faces.size() == tier.outline.size());

    auto expectedArea = 4.0 * (10 * 16 + 20 * 23 + 10 * 21);
    check(isNear(Shapes::twiceSignedArea(tier.outline), -2.0 * expectedArea));

    auto& faces = tier.faces;
    check(faces[0].strips == eacp::Vector {3});
    check(faces[1].frontage == Frontage::partyWall);
    check(faces[2].strips == eacp::Vector {1, 2});
    check(faces[3].strips == eacp::Vector {1});
    check(faces[4].strips == eacp::Vector {2, 2, 2});
    check(faces[6].strips == eacp::Vector {2, 1});

    for (auto index = 0; index < facesPerHalf; ++index)
    {
        auto [x, z] = tier.outline[index];
        auto [oppositeX, oppositeZ] = tier.outline[index + facesPerHalf];
        check(isNear(x + oppositeX, 10.0) && isNear(z + oppositeZ, 6.0));
        check(faces[index].strips == faces[index + facesPerHalf].strips);
    }
};

auto tEmpire = test("Landmarks/theEmpireStateBuildingRisesInSevenSteps") = []
{
    struct Expected
    {
        float top;
        int windowsSouth;
        int windowsEast;
    };

    constexpr auto steps = std::array {Expected {78.13f, 30, 16},
                                       Expected {93.01f, 22, 10},
                                       Expected {111.62f, 24, 14},
                                       Expected {267.94f, 20, 14},
                                       Expected {301.43f, 20, 10},
                                       Expected {316.32f, 14, 8},
                                       Expected {320.04f, 5, 4}};

    auto& tiers = findLandmark(empireState)->tiers;
    auto& podium = tiers[0];
    check(podium.faces[0].strips.size() == 21);
    check(podium.faces[1].strips.size() == 9);
    check(podium.faces[3].frontage == Frontage::partyWall);

    constexpr auto firstStep = 2;
    check(tiers.size() == firstStep + (int) steps.size());
    auto below = podium.top;

    for (auto index = 0; index < (int) steps.size(); ++index)
    {
        auto& tier = tiers[firstStep + index];
        auto& expected = steps[(std::size_t) index];
        check(isNear(tier.bottom, below));
        check(isNear(tier.top, expected.top, 0.02));
        below = tier.top;

        auto half = tier.faces.size() / 2;
        auto windowsSouth = 0;

        for (auto face = 0; face < half - 1; ++face)
        {
            auto [fromX, fromZ] = tier.outline[face];
            auto [toX, toZ] = tier.outline[face + 1];

            if (isNear(fromZ, toZ))
                windowsSouth += countWindows(tier.faces[face]);
        }

        check(windowsSouth == expected.windowsSouth);
        check(countWindows(tier.faces[half - 1]) == expected.windowsEast);
    }
};

auto tWalls = test("Landmarks/everyStripIsOneWallOfItsFace") = []
{
    auto& landmark = *findLandmark(empireState);
    auto shaped = ShapedLandmark {landmark};
    auto& walls = shaped.mesh.walls;

    check(shaped.records.size() == walls.size());
    check((int) shaped.mesh.numParts == landmark.tiers.size());

    auto wall = 0;

    for (auto tierIndex = 0; tierIndex < landmark.tiers.size(); ++tierIndex)
    {
        auto& tier = landmark.tiers[tierIndex];

        for (auto edge = 0; edge < tier.outline.size(); ++edge)
        {
            auto from = tier.outline[edge];
            auto to = tier.outline[(edge + 1) % tier.outline.size()];
            auto& strips = tier.faces[edge].strips;
            auto width = 0.0;

            for (auto strip = 0; strip < std::max(1, strips.size()); ++strip, ++wall)
            {
                auto& record = shaped.records[wall];
                check((int) record.building == tierIndex);
                check((int) record.elevation
                      == (strips.empty() ? 0 : strips[strip]));
                check(record.frontage == tier.faces[edge].frontage);
                width += record.width;
            }

            check(isNear(width, std::hypot(to.x - from.x, to.z - from.z)));
        }
    }

    check(wall == walls.size());
};

auto tStoreys = test("Landmarks/storeysCarryOnFromTierToTier") = []
{
    auto& landmark = *findLandmark(empireState);
    auto shaped = ShapedLandmark {landmark};
    auto base = shaped.terrain.heightAt(landmark.frame.centre);

    for (auto& record: shaped.records)
    {
        auto& tier = landmark.tiers[(int) record.building];
        check(isNear(record.floorY + record.rise, base + tier.top));

        if (tier.bottom > 0.f)
        {
            check(record.firstStorey == 0.f);
            check(record.startFloor == tier.firstStorey);
            check(isNear(record.rise / (record.floors - 1), 3.7218));
        }
        else if (record.frontage == Frontage::street)
        {
            check(isNear(record.floorY + record.firstStorey,
                         base + tier.groundStoreyHeight));
            check(record.floors == tier.storeys);
        }
    }
};

auto tRoofs = test("Landmarks/roofsCoverTheirTiers") = []
{
    auto& landmark = *findLandmark(empireState);
    auto shaped = ShapedLandmark {landmark};
    auto& mesh = shaped.mesh;
    auto areas = eacp::Vector<double>(landmark.tiers.size());

    for (auto first = 0; first < mesh.roofIndices.size(); first += 3)
    {
        auto corner = [&](int index)
        { return mesh.roofVertices[(int) mesh.roofIndices[first + index]]; };

        auto a = corner(0);
        auto b = corner(1);
        auto c = corner(2);
        auto twiceArea = ((double) b.z - a.z) * ((double) c.x - a.x)
                         - ((double) b.x - a.x) * ((double) c.z - a.z);

        check(twiceArea > -1e-3);
        areas[(int) a.part] += twiceArea / 2.0;
    }

    for (auto index = 0; index < areas.size(); ++index)
    {
        auto twiceArea = Shapes::twiceSignedArea(landmark.tiers[index].outline);
        check(isNear(areas[index], -twiceArea / 2.0, 0.5));
    }
};
} // namespace LandmarksTests
