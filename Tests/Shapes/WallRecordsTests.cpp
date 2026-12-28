#include <blendiny/Shapes/BuildingLook.h>
#include <blendiny/Shapes/SohoBuildings.h>
#include <blendiny/Shapes/WallRecords.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

namespace WallRecordsTests
{
using namespace nano;
using namespace blendiny;
using Shapes::Frontage;
using Shapes::sohoEdgeFrontagesOf;
using Shapes::WallRecord;
using Records = eacp::Vector<WallRecord>;

constexpr auto flatGround = 5.f;
constexpr auto walkUp = 1;
constexpr auto curtainWall = 7;
constexpr auto spansTheHighLine = 1012541;

// A grid over 80 m around the origin that climbs towards +x.
World::Terrain terrainRising(float metresPerMetre)
{
    constexpr auto spacing = 4;
    constexpr auto numSamples = 21;
    constexpr auto corner = -40;

    auto relief = eacp::Vector<std::uint8_t> {};

    auto write = [&](int value, int numBytes)
    {
        for (auto byte = 0; byte < numBytes; ++byte)
            relief.add((std::uint8_t) ((std::uint32_t) value >> (8 * byte)));
    };

    for (auto field: {0x31594e43, corner, corner, numSamples, numSamples, spacing})
        write(field, 4);

    for (auto row = 0; row < numSamples; ++row)
        for (auto column = 0; column < numSamples; ++column)
        {
            auto x = (float) (corner + column * spacing);
            write((int) std::lround((flatGround + x * metresPerMetre) * 100.f), 2);
        }

    return World::Terrain {{relief.getVector().data(), relief.size()}};
}

bool isNear(float value, float expected, float tolerance = 0.002f)
{
    return std::abs(value - expected) <= tolerance;
}

// Its walls face west, south (+z), east and north, in that order.
World::Ring squareAround(World::PointXZ centre, float halfSize)
{
    auto [x, z] = centre;

    return {{x - halfSize, z - halfSize},
            {x - halfSize, z + halfSize},
            {x + halfSize, z + halfSize},
            {x + halfSize, z - halfSize}};
}

World::Building sixStoreyBox()
{
    auto building = World::Building {};
    building.height = 20.f;
    building.groundStoreyHeight = 4.f;
    building.floors = 6;
    building.type = walkUp;
    building.outline = squareAround({}, 10.f);
    building.edgeStreets = {0, -1, 3, -2};
    return building;
}

World::Building podiumWithTower(const World::Ring& tower)
{
    auto building = sixStoreyBox();
    building.floors = 11;
    building.height = 44.f;
    building.roofSurvey = eacp::Vector<World::RoofSection> {
        {12.f, 0.f, building.outline, {}}, {44.f, 12.f, tower, {}}};
    return building;
}

Records recordsOf(const World::Building& building,
                  const World::Terrain& terrain = terrainRising(0.f))
{
    auto prisms = Shapes::prismsOf(building, terrain);
    auto frontages = Shapes::edgeFrontagesOf(building);
    auto mesh = Shapes::BuildingMesh {};
    auto records = Records {};

    addBuilding(mesh, prisms, terrain);
    addWallRecords(
        records, {building, prisms, frontages, building.type}, mesh, terrain);
    check(records.size() == mesh.walls.size());
    return records;
}

eacp::Vector<Frontage> frontagesOf(const Records& records)
{
    auto frontages = eacp::Vector<Frontage> {};

    for (auto& record: records)
        frontages.add(record.frontage);

    return frontages;
}

eacp::Vector<int> startColumnsOf(const Records& records)
{
    auto columns = eacp::Vector<int> {};

    for (auto& record: records)
        columns.add(record.startColumn);

    return columns;
}

auto tFlat = test("WallRecords/flatGroundKeepsTheSurveyedStoreys") = []
{
    auto records = recordsOf(sixStoreyBox());

    check(frontagesOf(records)
          == eacp::Vector {Frontage::street,
                           Frontage::openSide,
                           Frontage::street,
                           Frontage::partyWall});
    check(startColumnsOf(records) == eacp::Vector {0, 16, 32, 48});

    for (auto& record: records)
    {
        check(isNear(record.width, 20.f));
        check(isNear(record.floorY, flatGround));
        check(isNear(record.rise, 20.f));
        check(isNear(record.firstStorey, 4.f));
        check(record.floors == 6);
        check(record.startFloor == 0);
        check(record.elevation == 0);
    }
};

auto tGentleSlope = test("WallRecords/streetStoreyTakesUpAGentleSlope") = []
{
    auto records = recordsOf(sixStoreyBox(), terrainRising(0.1f));

    auto& downhill = records[0];
    check(isNear(downhill.floorY, 3.978f));
    check(isNear(downhill.rise, 21.022f));
    check(isNear(downhill.firstStorey, 5.022f));
    check(downhill.floors == 6);

    auto& openSide = records[1];
    check(isNear(openSide.floorY, flatGround));
    check(isNear(openSide.firstStorey, 4.f));

    auto& uphill = records[2];
    check(isNear(uphill.floorY, 6.022f));
    check(isNear(uphill.rise, 18.978f));
    check(isNear(uphill.firstStorey, 2.978f));
    check(uphill.floors == 6);

    for (auto& record: {downhill, uphill})
    {
        check(record.startFloor == 0);
        check(isNear(record.floorY + record.firstStorey, flatGround + 4.f));
    }
};

auto tSteepSlope = test("WallRecords/steepSlopeAddsAndBuriesStoreys") = []
{
    auto records = recordsOf(sixStoreyBox(), terrainRising(0.3f));

    auto& downhill = records[0];
    check(isNear(downhill.floorY, 1.934f));
    check(downhill.floors == 7);
    check(downhill.startFloor == -1);
    check(isNear(downhill.firstStorey, 7.066f - 3.2f));

    auto& uphill = records[2];
    check(isNear(uphill.floorY, 8.066f));
    check(uphill.floors == 5);
    check(uphill.startFloor == 1);
    check(isNear(uphill.firstStorey, 0.934f + 3.2f));
};

auto tBuried = test("WallRecords/buriedStreetWallKeepsASliver") = []
{
    auto building = sixStoreyBox();
    building.height = 3.f;
    building.floors = 1;

    auto uphill = recordsOf(building, terrainRising(0.5f))[2];
    check(isNear(uphill.floorY, flatGround + 2.25f));
    check(isNear(uphill.rise, 0.75f));
    check(isNear(uphill.firstStorey, 0.75f));
    check(uphill.floors == 1);
};

auto tSurvey = test("WallRecords/surveyPartsShareTheBuildingsStoreys") = []
{
    auto records = recordsOf(podiumWithTower(squareAround({-3.f, 0.f}, 6.f)));
    check(records.size() == 8);
    check(startColumnsOf(records) == eacp::Vector {0, 16, 32, 48, 0, 10, 20, 30});

    for (auto index = 0; index < 4; ++index)
    {
        check(records[index].floors == 3);
        check(isNear(records[index].rise, 12.f));
        check(isNear(records[index].firstStorey, 4.f));
    }

    for (auto index = 4; index < 8; ++index)
    {
        auto& record = records[index];
        check(isNear(record.floorY, flatGround + 12.f));
        check(isNear(record.rise, 32.f));
        check(record.firstStorey == 0.f);
        check(record.floors == 9);
        check(record.startFloor == 2);
    }
};

struct Tier
{
    float start = 0.f;
    float top = 0.f;
    int floors = 0;
    int startFloor = 0;
};

void checkSetbackRecords(int type, const eacp::Vector<Tier>& tiers)
{
    auto building = sixStoreyBox();
    building.height = 104.f;
    building.floors = 41;
    building.type = type;
    building.outline = squareAround({}, 20.f);

    auto records = recordsOf(building);
    check(records.size() == tiers.size() * 4);

    for (auto index = 0; index < records.size(); ++index)
    {
        auto& record = records[index];
        auto& tier = tiers[index / 4];
        auto isGrounded = index < 4;

        check(isNear(record.floorY, flatGround + tier.start));
        check(isNear(record.rise, tier.top - tier.start));
        check(isNear(record.firstStorey, isGrounded ? 4.f : 0.f));
        check(record.floors == tier.floors);
        check(record.startFloor == tier.startFloor);
        check(index % 4 != 0 || record.startColumn == 0);
        check(isGrounded || record.frontage == Frontage::openSide);
    }

    check(records[0].frontage == Frontage::street);
    check(records[3].frontage == Frontage::partyWall);
}

auto tSetbacks = test("WallRecords/inferredSetbacksShareTheBuildingsStoreys") = []
{
    constexpr auto olderOffice = 4;

    checkSetbackRecords(olderOffice,
                        {{0.f, 36.5f, 14, 0},
                         {36.5f, 61.5f, 11, 13},
                         {61.5f, 81.5f, 9, 23},
                         {81.5f, 99.f, 8, 31},
                         {99.f, 104.f, 3, 38}});

    checkSetbackRecords(curtainWall, {{0.f, 21.5f, 8, 0}, {21.5f, 104.f, 34, 7}});
};

Frontage westFrontageOf(const World::Building& building)
{
    return recordsOf(building)[4].frontage;
}

World::Building towerBehindTheStreet(float setback, float halfSize = 6.f)
{
    return podiumWithTower(squareAround({setback + halfSize - 10.f, 0.f}, halfSize));
}

auto tUpperFrontage = test("WallRecords/partsCloseToAStreetEdgeFaceTheStreet") = []
{
    auto tower = recordsOf(towerBehindTheStreet(2.f));
    check(tower[4].frontage == Frontage::street);
    check(tower[5].frontage == Frontage::openSide);
    check(tower[6].frontage == Frontage::openSide);
    check(tower[7].frontage == Frontage::openSide);

    check(westFrontageOf(towerBehindTheStreet(2.5f)) == Frontage::openSide);

    auto high = towerBehindTheStreet(1.f);
    (*high.roofSurvey)[1].start = 25.f;
    check(westFrontageOf(high) == Frontage::openSide);

    auto low = towerBehindTheStreet(1.f);
    (*low.roofSurvey)[1].top = 14.f;
    check(westFrontageOf(low) == Frontage::openSide);

    auto narrow = towerBehindTheStreet(1.f, 1.25f);
    check(westFrontageOf(narrow) == Frontage::street);
    narrow.type = curtainWall;
    check(westFrontageOf(narrow) == Frontage::openSide);
};

auto tCourtyard = test("WallRecords/courtyardWallsAreOpenAndContinueTheColumns") = []
{
    auto building = sixStoreyBox();
    building.edgeStreets = {0, 0, -2, -2};
    building.holes = {squareAround({}, 4.f)};

    auto records = recordsOf(building, terrainRising(0.1f));
    check(records.size() == 8);
    check(startColumnsOf(records) == eacp::Vector {0, 16, 32, 48, 64, 71, 78, 85});

    for (auto index = 4; index < 8; ++index)
    {
        check(records[index].frontage == Frontage::openSide);
        check(isNear(records[index].floorY, flatGround));
        check(isNear(records[index].firstStorey, 4.f));
    }
};

auto tHighLine = test("WallRecords/buildingsOverTheHighLineHaveNoGroundStorey") = []
{
    auto building = sixStoreyBox();
    building.bin = spansTheHighLine;
    building.height = 30.f;

    auto records = recordsOf(building);
    check(records.size() == 4);
    check(records[0].frontage == Frontage::street);
    check(records[3].frontage == Frontage::openSide);

    for (auto& record: records)
    {
        check(isNear(record.floorY, flatGround + 14.1f));
        check(isNear(record.rise, 15.9f));
        check(record.firstStorey == 0.f);
        check(record.floors == 7);
        check(record.startFloor == 0);
    }

    building.roofSurvey = eacp::Vector<World::RoofSection> {
        {10.f, 0.f, building.outline, {}}, {30.f, 10.f, squareAround({}, 5.f), {}}};
    auto surveyed = recordsOf(building);
    check(surveyed.size() == 4);
    check(isNear(surveyed[0].floorY, flatGround + 14.1f));
    check(surveyed[0].startFloor == 2);
};

auto tSharedMesh = test("WallRecords/buildingsShareOneTable") = []
{
    auto terrain = terrainRising(0.f);
    auto building = podiumWithTower(squareAround({}, 5.f));
    auto prisms = Shapes::prismsOf(building, terrain);
    auto frontages = Shapes::edgeFrontagesOf(building);
    auto mesh = Shapes::BuildingMesh {};
    auto records = Records {};

    for (auto index: {0u, 1u})
    {
        addBuilding(mesh, prisms, terrain);
        addWallRecords(records,
                       {building, prisms, frontages, building.type, index},
                       mesh,
                       terrain);
    }

    check(records.size() == 16);

    for (auto index = 0; index < 8; ++index)
    {
        auto& first = records[index];
        auto& second = records[index + 8];
        check(first.building == 0);
        check(second.building == 1);
        check(first.startColumn == second.startColumn);
        check(first.floorY == second.floorY);
        check(first.floors == second.floors);
    }
};

auto tSohoFronts = test("WallRecords/sohoWallsFaceTheirRecordedFronts") = []
{
    auto building = World::Building {};
    building.bin = 7;
    building.outline = squareAround({}, 10.f);

    auto front = World::SohoFront {};
    front.bin = 7;
    front.position = {0.f, 10.5f};
    front.width = 20.f;

    auto party = Frontage::partyWall;
    check(sohoEdgeFrontagesOf(building, {{front}, {}})
          == eacp::Vector {party, Frontage::street, party, party});

    front.bin = 8;
    auto open = Frontage::openSide;
    check(sohoEdgeFrontagesOf(building, {{front}, {}})
          == eacp::Vector {open, open, open, open});
};

struct FrontageCounts
{
    bool operator==(const FrontageCounts&) const = default;

    void add(Frontage frontage)
    {
        partyWalls += frontage == Frontage::partyWall ? 1 : 0;
        openSides += frontage == Frontage::openSide ? 1 : 0;
        streets += frontage == Frontage::street ? 1 : 0;
    }

    int partyWalls = 0;
    int openSides = 0;
    int streets = 0;
};

auto tWholeCity = test("WallRecords/everyWallInTheCityHasARecord") = []
{
    auto terrain = World::Terrain::embedded();
    auto styles = Shapes::StyleTable::embedded();
    auto tiles = World::TileArchive::embedded().loadAll();

    auto groundedWalls = FrontageCounts {};
    auto raisedBuildingEdges = FrontageCounts {};
    auto allWalls = FrontageCounts {};
    auto mesh = Shapes::BuildingMesh {};
    auto records = Records {};
    auto numWrong = 0;
    auto highestColumn = 0;
    auto mostFloors = 0;
    auto lowestFloor = 0;
    auto highestFloor = 0;
    auto buildingIndex = 0u;

    for (auto& tile: tiles)
        for (auto& building: tile.buildings)
        {
            auto prisms = Shapes::prismsOf(building, terrain);
            auto firstPart = mesh.numParts;
            auto firstWall = mesh.walls.size();
            addBuilding(mesh, prisms, terrain);

            auto frontages = Shapes::edgeFrontagesOf(building);
            auto type = lookOf(building, styles).type;
            addWallRecords(records,
                           {building, prisms, frontages, type, buildingIndex},
                           mesh,
                           terrain);

            auto standsOnGround = prisms[0].standsOnGround;

            if (!standsOnGround)
                for (auto frontage: frontages)
                    raisedBuildingEdges.add(frontage);

            for (auto index = firstWall; index < mesh.walls.size(); ++index)
            {
                auto& wall = mesh.walls[index];
                auto& record = records[index];
                allWalls.add(record.frontage);

                if (standsOnGround && wall.part == firstPart
                    && wall.ring == Shapes::Wall::outlineRing)
                    groundedWalls.add(record.frontage);

                auto isRight = record.width == wall.width && record.rise > 0.f
                               && record.floors > 0
                               && isNear(record.floorY + record.rise, wall.top)
                               && record.firstStorey <= record.rise
                               && record.building == buildingIndex;
                numWrong += isRight ? 0 : 1;
                highestColumn = std::max(highestColumn, (int) record.startColumn);
                mostFloors = std::max(mostFloors, (int) record.floors);
                lowestFloor = std::min(lowestFloor, (int) record.startFloor);
                highestFloor = std::max(highestFloor, (int) record.startFloor);
            }

            ++buildingIndex;
        }

    check(records.size() == mesh.walls.size());
    check(records.size() == 836852);
    check(numWrong == 0);

    // Together these are every outline edge in the city: 97,749, 203,376 and
    // 93,546.
    check(groundedWalls == FrontageCounts {93541, 203367, 97727});
    check(raisedBuildingEdges == FrontageCounts {5, 9, 22});
    check(allWalls == FrontageCounts {93541, 619200, 124111});

    check(highestColumn == 2451);
    check(mostFloors == 121);
    check(lowestFloor == -2);
    check(highestFloor == 127);
};

auto tSohoCity = test("WallRecords/everySohoBuildingHasAFront") = []
{
    auto soho = World::Soho::embedded();
    auto buildings = Shapes::sohoBuildings(soho, World::CityPlan::embedded());
    auto counts = FrontageCounts {};

    for (auto& building: buildings)
        for (auto frontage: sohoEdgeFrontagesOf(building, soho))
            counts.add(frontage);

    check(buildings.size() == 330);
    check(counts == FrontageCounts {2138, 0, 564});
};
} // namespace WallRecordsTests
