#include <blendiny/Shapes/BuildingPrisms.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

using namespace nano;
using namespace blendiny;

namespace BuildingPrismsTests
{
constexpr auto groundAtOrigin = 6.4f;

const World::Terrain& cityTerrain()
{
    static const auto terrain = World::Terrain::embedded();
    return terrain;
}

bool isNear(float value, float expected)
{
    return std::abs(value - expected) <= 0.001f;
}

World::Ring squareAround(World::PointXZ centre, float halfSize)
{
    auto [x, z] = centre;

    return {{x - halfSize, z - halfSize},
            {x - halfSize, z + halfSize},
            {x + halfSize, z + halfSize},
            {x + halfSize, z - halfSize}};
}

World::Ring reversedSquareAround(World::PointXZ centre, float halfSize)
{
    auto ring = squareAround(centre, halfSize);
    std::ranges::reverse(ring);
    return ring;
}

World::Building plainBuilding()
{
    auto building = World::Building {};
    building.height = 20.f;
    building.outline = squareAround({}, 10.f);
    return building;
}

World::RoofSection roofSection(float start, float top, const World::Ring& outline)
{
    auto section = World::RoofSection {};
    section.start = start;
    section.top = top;
    section.outline = outline;
    return section;
}

// For a ring that is convex around `centre`.
bool normalsPointAway(const World::Ring& ring, World::PointXZ centre)
{
    for (auto index = 0; index < ring.size(); ++index)
    {
        auto from = ring[index];
        auto to = ring[(index + 1) % ring.size()];
        auto normal = World::PointXZ {from.z - to.z, to.x - from.x};
        auto outwards =
            normal.x * (from.x - centre.x) + normal.z * (from.z - centre.z);

        if (outwards <= 0.f)
            return false;
    }

    return true;
}

bool normalsPointTowards(const World::Ring& ring, World::PointXZ centre)
{
    auto backwards = ring;
    std::ranges::reverse(backwards);
    return normalsPointAway(backwards, centre);
}

auto tPlain = test("BuildingPrisms/plainBuildingIsOnePrism") = []
{
    auto building = plainBuilding();
    auto prisms = Shapes::prismsOf(building, cityTerrain());

    check(prisms.size() == 1);
    check(isNear(prisms[0].bottom, groundAtOrigin));
    check(isNear(prisms[0].top, groundAtOrigin + 20.f));
    check(prisms[0].standsOnGround);
    check(prisms[0].outline == building.outline);
    check(prisms[0].holes.empty());
    check(normalsPointAway(prisms[0].outline, {}));
};

auto tCourtyard = test("BuildingPrisms/courtyardWallsFaceTheCourtyard") = []
{
    auto building = plainBuilding();
    building.holes = {squareAround({-4.f, 0.f}, 2.f),
                      reversedSquareAround({4.f, 0.f}, 2.f)};

    auto prisms = Shapes::prismsOf(building, cityTerrain());

    check(prisms.size() == 1);
    check(prisms[0].holes.size() == 2);
    check(normalsPointTowards(prisms[0].holes[0], {-4.f, 0.f}));
    check(normalsPointTowards(prisms[0].holes[1], {4.f, 0.f}));
};

auto tWinding = test("BuildingPrisms/reversedOutlinesAreTurnedAround") = []
{
    auto building = plainBuilding();
    building.outline = reversedSquareAround({}, 10.f);
    building.roofSurvey = eacp::Vector<World::RoofSection> {
        roofSection(0.f, 15.f, building.outline),
        roofSection(15.f, 25.f, reversedSquareAround({}, 4.f))};

    auto prisms = Shapes::prismsOf(building, cityTerrain());

    check(prisms.size() == 2);
    check(normalsPointAway(prisms[0].outline, {}));
    check(normalsPointAway(prisms[1].outline, {}));
};

auto tFarWinding = test("BuildingPrisms/smallFarRingsKeepTheirWinding") = []
{
    auto centre = World::PointXZ {1500.f, -18000.f};
    auto building = plainBuilding();
    building.outline = reversedSquareAround(centre, 0.25f);

    auto prisms = Shapes::prismsOf(building, cityTerrain());

    check(prisms.size() == 1);
    check(normalsPointAway(prisms[0].outline, centre));
};

auto tSurvey = test("BuildingPrisms/surveyAddsAPrismPerHigherPart") = []
{
    auto building = plainBuilding();
    building.holes = {squareAround({}, 1.f)};

    auto tower = roofSection(12.f, 40.f, squareAround({}, 5.f));
    tower.holes = {squareAround({}, 1.f)};
    auto annex = roofSection(12.f, 18.f, squareAround({7.f, 7.f}, 2.f));
    building.roofSurvey = eacp::Vector<World::RoofSection> {
        tower, roofSection(0.f, 12.f, building.outline), annex};

    auto prisms = Shapes::prismsOf(building, cityTerrain());

    check(prisms.size() == 3);

    check(isNear(prisms[0].bottom, groundAtOrigin));
    check(isNear(prisms[0].top, groundAtOrigin + 12.f));
    check(prisms[0].standsOnGround);
    check(prisms[0].outline == building.outline);
    check(prisms[0].holes.size() == 1);

    check(isNear(prisms[1].bottom, groundAtOrigin + 12.f));
    check(isNear(prisms[1].top, groundAtOrigin + 40.f));
    check(!prisms[1].standsOnGround);
    check(prisms[1].outline == tower.outline);
    check(prisms[1].holes.size() == 1);
    check(normalsPointTowards(prisms[1].holes[0], {}));

    check(isNear(prisms[2].top, groundAtOrigin + 18.f));
    check(prisms[2].outline == annex.outline);
};

auto tSkippedParts = test("BuildingPrisms/partsWithoutTheirOwnWallsAreLeftOut") = []
{
    auto building = plainBuilding();
    auto part = squareAround({}, 5.f);
    building.roofSurvey =
        eacp::Vector<World::RoofSection> {roofSection(0.f, 12.f, building.outline),
                                          roofSection(8.f, 12.f, part),
                                          roofSection(0.f, 30.f, part),
                                          roofSection(12.f, 12.05f, part)};

    auto prisms = Shapes::prismsOf(building, cityTerrain());

    check(prisms.size() == 1);
    check(isNear(prisms[0].top, groundAtOrigin + 12.f));
};

auto tEmptySurvey = test("BuildingPrisms/emptySurveyUsesTheBuildingsHeight") = []
{
    auto building = plainBuilding();
    building.roofSurvey.emplace();

    auto prisms = Shapes::prismsOf(building, cityTerrain());

    check(prisms.size() == 1);
    check(isNear(prisms[0].top, groundAtOrigin + 20.f));
};

auto tSlope = test("BuildingPrisms/slopedGroundIsReadAtTheCentreOfTheBounds") = []
{
    auto building = plainBuilding();
    building.outline = {{1716.f, 2128.f},
                        {1716.f, 2136.f},
                        {1718.f, 2136.f},
                        {1718.f, 2130.f},
                        {1724.f, 2130.f},
                        {1724.f, 2128.f}};

    auto prisms = Shapes::prismsOf(building, cityTerrain());

    check(prisms.size() == 1);
    check(isNear(prisms[0].bottom, 6.2925f));
    check(isNear(prisms[0].top, 26.2925f));
};

auto tHighLine = test("BuildingPrisms/buildingsOverTheHighLineStartAboveIt") = []
{
    auto building = plainBuilding();
    building.bin = 1012541;
    building.height = 40.f;

    auto raised = Shapes::prismsOf(building, cityTerrain());
    check(raised.size() == 1);
    check(isNear(raised[0].bottom, groundAtOrigin + 14.1f));
    check(isNear(raised[0].top, groundAtOrigin + 40.f));
    check(!raised[0].standsOnGround);
    check(!raised[0].surveySection);

    building.roofSurvey = eacp::Vector<World::RoofSection> {
        roofSection(0.f, 12.f, building.outline),
        roofSection(12.f, 40.f, squareAround({}, 5.f)),
        roofSection(20.f, 30.f, squareAround({}, 3.f))};

    auto surveyed = Shapes::prismsOf(building, cityTerrain());
    check(surveyed.size() == 2);
    check(surveyed[0].surveySection == 1);
    check(isNear(surveyed[0].bottom, groundAtOrigin + 14.1f));
    check(isNear(surveyed[1].bottom, groundAtOrigin + 20.f));
};

constexpr auto olderOffice = 4;
constexpr auto postwarApartments = 5;
constexpr auto midCenturyOffice = 6;
constexpr auto curtainWall = 7;

// A storey every 2.5 m above the ground storey.
World::Building unsurveyedTower(int type, World::PointXZ centre = {})
{
    auto building = World::Building {};
    building.height = 104.f;
    building.groundStoreyHeight = 4.f;
    building.floors = 41;
    building.type = type;
    building.outline = squareAround(centre, 20.f);
    return building;
}

bool isSquareAround(const World::Ring& ring, World::PointXZ centre, float halfSize)
{
    auto isNearPoint = [](World::PointXZ a, World::PointXZ b)
    { return isNear(a.x, b.x) && isNear(a.z, b.z); };

    return std::ranges::equal(ring, squareAround(centre, halfSize), isNearPoint);
}

struct Tier
{
    float top = 0.f;
    float halfSize = 0.f;
};

void checkTiers(const World::Building& building,
                World::PointXZ centre,
                const eacp::Vector<Tier>& tiers)
{
    auto prisms = Shapes::prismsOf(building, cityTerrain());
    check(prisms.size() == tiers.size());

    auto base = prisms[0].bottom;
    auto bottom = 0.f;

    for (auto index = 0; index < prisms.size(); ++index)
    {
        auto& prism = prisms[index];
        check(isNear(prism.bottom - base, bottom));
        check(isNear(prism.top - base, tiers[index].top));
        check(isSquareAround(prism.outline, centre, tiers[index].halfSize));
        check(normalsPointAway(prism.outline, centre));
        check(prism.standsOnGround == (index == 0));
        check(prism.isInferredSetback == (index > 0));
        check(!prism.surveySection);
        bottom = tiers[index].top;
    }
}

auto tSetbacks = test("BuildingPrisms/unsurveyedTowersStepBackByType") = []
{
    checkTiers(unsurveyedTower(olderOffice),
               {},
               {{36.5f, 20.f},
                {61.5f, 16.8f},
                {81.5f, 14.f},
                {99.f, 11.4f},
                {104.f, 8.4f}});

    for (auto type: {postwarApartments, midCenturyOffice})
        checkTiers(unsurveyedTower(type),
                   {},
                   {{24.f, 20.f}, {94.f, 16.4f}, {104.f, 14.4f}});

    auto centre = World::PointXZ {30.f, 10.f};
    checkTiers(unsurveyedTower(curtainWall, centre),
               centre,
               {{21.5f, 20.f}, {104.f, 14.4f}});
};

auto tEnvelopeSetbacks =
    test("BuildingPrisms/envelopeTableDecidesTheTypeOfSetbacks") = []
{
    constexpr auto curtainWallByEnvelope = 1000020;

    auto building = unsurveyedTower(olderOffice);
    building.bin = curtainWallByEnvelope;
    checkTiers(building, {}, {{21.5f, 20.f}, {104.f, 14.4f}});
};

bool isPlainBox(const World::Building& building)
{
    auto prisms = Shapes::prismsOf(building, cityTerrain());

    return prisms.size() == 1 && !prisms[0].isInferredSetback
           && isNear(prisms[0].top - prisms[0].bottom, building.height);
}

auto tNoSetbacks = test("BuildingPrisms/otherUnsurveyedBuildingsStayWhole") = []
{
    auto low = unsurveyedTower(olderOffice);
    low.height = 52.f;
    check(isPlainBox(low));
    low.height = 52.1f;
    check(!isPlainBox(low));

    auto fewFloors = unsurveyedTower(olderOffice);
    fewFloors.floors = 12;
    check(isPlainBox(fewFloors));
    fewFloors.floors = 13;
    check(!isPlainBox(fewFloors));

    auto slim = unsurveyedTower(olderOffice);
    slim.outline = squareAround({}, 12.5f);
    check(isPlainBox(slim));
    slim.outline = squareAround({}, 12.6f);
    check(!isPlainBox(slim));

    auto withCourtyard = unsurveyedTower(olderOffice);
    withCourtyard.holes = {squareAround({}, 4.f)};
    check(isPlainBox(withCourtyard));

    auto openInTheMiddle = unsurveyedTower(olderOffice);
    openInTheMiddle.outline = {{-20.f, -20.f},
                               {-20.f, 20.f},
                               {20.f, 20.f},
                               {20.f, 10.f},
                               {-10.f, 10.f},
                               {-10.f, -20.f}};
    check(isPlainBox(openInTheMiddle));

    for (auto type: {0, 1, 2, 3, 8, 9})
        check(isPlainBox(unsurveyedTower(type)));
};

auto tSurveyedTower = test("BuildingPrisms/surveyedTowersGetNoSetbacks") = []
{
    auto building = unsurveyedTower(olderOffice);
    building.roofSurvey =
        eacp::Vector<World::RoofSection> {roofSection(0.f, 104.f, building.outline)};

    check(isPlainBox(building));
};

struct PrismTally
{
    void add(const World::Building& building,
             const eacp::Vector<Shapes::Prism>& prisms)
    {
        numPrisms += prisms.size();
        numWithoutPrisms += prisms.empty() ? 1 : 0;

        if (!prisms.empty())
        {
            numNotOnGround += prisms[0].standsOnGround ? 0 : 1;
        }

        numWithSetbacks +=
            !prisms.empty() && prisms.back().isInferredSetback ? 1 : 0;

        for (auto& prism: prisms)
        {
            numSetbacks += prism.isInferredSetback ? 1 : 0;
            numOutlinesTurned +=
                prism.outlineWinding == Shapes::Winding::surveyed ? 0 : 1;
            numUpsideDown += prism.top > prism.bottom ? 0 : 1;
            numDegenerate += prism.outline.size() < 3 ? 1 : 0;
            numHoles += prism.holes.size();
        }
    }

    int numPrisms = 0;
    int numSetbacks = 0;
    int numWithSetbacks = 0;
    int numHoles = 0;
    int numWithoutPrisms = 0;
    int numNotOnGround = 0;
    int numUpsideDown = 0;
    int numDegenerate = 0;
    int numOutlinesTurned = 0;
};

auto tWholeCity = test("BuildingPrisms/everyBuildingInTheCityHasPrisms") = []
{
    auto tiles = World::TileArchive::embedded().loadAll();
    auto tally = PrismTally {};

    for (auto& tile: tiles)
        for (auto& building: tile.buildings)
            tally.add(building, Shapes::prismsOf(building, cityTerrain()));

    constexpr auto numSpanningTheHighLine = 4;

    check(tally.numPrisms == 96776 + 663);
    check(tally.numSetbacks == 663);
    check(tally.numWithSetbacks == 389);
    check(tally.numHoles == 2698);
    check(tally.numWithoutPrisms == 0);
    check(tally.numNotOnGround == numSpanningTheHighLine);
    check(tally.numUpsideDown == 0);
    check(tally.numDegenerate == 0);
    check(tally.numOutlinesTurned == 0);
};
} // namespace BuildingPrismsTests
