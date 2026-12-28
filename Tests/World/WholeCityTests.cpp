#include "Common.h"

#include <blendiny/World/CityPlan.h>
#include <blendiny/World/TileArchive.h>

#include <algorithm>
#include <map>
#include <set>

using namespace nano;
using namespace blendiny::World;

namespace WholeCityTests
{
struct CitySummary
{
    void add(const Building& building)
    {
        ++numBuildings;
        numSurveyed += building.roofSurvey ? 1 : 0;
        bins.insert(building.bin);
        tallest = std::max(tallest, building.height);

        for (auto street: building.edgeStreets)
            highestStreet = std::max(highestStreet, street);

        for (auto [x, z]: building.outline)
        {
            lowest = {std::min(lowest.x, x), std::min(lowest.z, z)};
            highest = {std::max(highest.x, x), std::max(highest.z, z)};
        }
    }

    int numBuildings = 0;
    int numSurveyed = 0;
    int highestStreet = 0;
    float tallest = 0.f;
    std::set<int> bins;
    PointXZ lowest;
    PointXZ highest;
};

auto tWholeCity = test("WholeCity/everyTileLoads") = []
{
    auto archive = TileArchive::embedded();
    auto keys = archive.keys();
    auto tiles = archive.loadAll();
    check(tiles.size() == keys.size());

    auto city = CitySummary {};

    for (auto index = 0; index < tiles.size(); ++index)
    {
        check(tiles[index].key == keys[index]);

        for (auto& building: tiles[index].buildings)
            city.add(building);
    }

    check(city.numBuildings == 44837);
    check((int) city.bins.size() == city.numBuildings);
    check(city.numSurveyed == 23529);
    check(city.tallest == 472.44f);
    check(WorldTests::toCentimetres(city.lowest.x) == -385976);
    check(WorldTests::toCentimetres(city.highest.x) == 239015);
    check(WorldTests::toCentimetres(city.lowest.z) == -1876406);
    check(WorldTests::toCentimetres(city.highest.z) == 516393);

    auto plan = CityPlan::embedded();
    check(city.highestStreet < plan.streetNames.size());

    for (auto& [bin, footprint]: plan.sohoFootprints)
        check(!city.bins.contains(bin));
};

bool isInside(PointXZ point, TileKey key)
{
    constexpr auto tolerance = 0.01f;
    auto origin = key.origin();
    auto x = point.x - origin.x;
    auto z = point.z - origin.z;

    return x >= -tolerance && x <= TileKey::sizeInMetres + tolerance
           && z >= -tolerance && z <= TileKey::sizeInMetres + tolerance;
}

auto tRoadMarkings = test("WholeCity/everyRoadMarkingLoads") = []
{
    auto counts = std::map<MarkingType, int> {};
    auto numMarkings = 0;
    auto numYellowSolidLines = 0;
    auto numOutside = 0;

    for (auto& tile: TileArchive::embedded().loadAll())
    {
        for (auto& marking: tile.roadMarkings)
        {
            ++numMarkings;
            ++counts[marking.type];
            numYellowSolidLines +=
                marking.type == MarkingType::SolidLine && marking.isYellow;
            numOutside += !isInside(marking.centre, tile.key);
        }
    }

    check(numMarkings == 58400);
    check(numYellowSolidLines == 3510);
    check(numOutside == 0);
    check(counts
          == std::map<MarkingType, int> {{MarkingType::Crosswalk, 13297},
                                         {MarkingType::StopBar, 7611},
                                         {MarkingType::DoubleYellowLine, 3662},
                                         {MarkingType::DashedLine, 9932},
                                         {MarkingType::GreenBikeLane, 2521},
                                         {MarkingType::BikeLane, 897},
                                         {MarkingType::SharedLane, 2303},
                                         {MarkingType::BusLane, 1156},
                                         {MarkingType::SolidLine, 17021}});
};

auto tTrees = test("WholeCity/everyTreeLoads") = []
{
    auto healthCounts = std::map<TreeHealth, int> {};
    auto speciesCounts = std::map<int, int> {};
    auto numTrees = 0;
    auto numUnsurveyed = 0;
    auto numOutside = 0;
    auto thickest = 0.f;

    for (auto& tile: TileArchive::embedded().loadAll())
    {
        for (auto& tree: tile.trees)
        {
            ++numTrees;
            ++healthCounts[tree.health];
            ++speciesCounts[tree.species];
            numUnsurveyed += !tree.trunkDiameter;
            numOutside += !isInside(tree.position, tile.key);
            thickest = std::max(thickest, tree.trunkDiameter.value_or(0.f));
        }
    }

    check(numTrees == 141814);
    check(numUnsurveyed == 143);
    check(numOutside == 0);
    check(thickest == 1.626f);
    check(healthCounts
          == std::map<TreeHealth, int> {{TreeHealth::Unknown, 266},
                                        {TreeHealth::Poor, 1819},
                                        {TreeHealth::Fair, 26996},
                                        {TreeHealth::Good, 112733}});

    check((int) speciesCounts.size() == 112);
    check(speciesCounts[0] == 9014);
    check(speciesCounts[1] == 25628);
    check(speciesCounts[3] == 16798);
    check(speciesCounts[6] == 17787);
    check(speciesCounts[8] == 13197);
    check(speciesCounts[9] == 13163);
};

auto tStreets = test("WholeCity/everyStreetLoads") = []
{
    auto classCounts = std::map<RoadClass, int> {};
    auto directionCounts = std::map<TravelDirection, int> {};
    auto numTilesWithStreets = 0;
    auto numStreets = 0;
    auto numUnnamed = 0;
    auto numOutside = 0;
    auto numNames = CityPlan::embedded().streetNames.size();

    for (auto& tile: TileArchive::embedded().loadAll())
    {
        numTilesWithStreets += !tile.streets.empty();

        for (auto& street: tile.streets)
        {
            auto midpoint = PointXZ {(street.start.x + street.end.x) / 2.f,
                                     (street.start.z + street.end.z) / 2.f};

            ++numStreets;
            ++classCounts[street.roadClass];
            ++directionCounts[street.direction];
            numUnnamed += street.street >= numNames;
            numOutside += !isInside(midpoint, tile.key);
        }
    }

    check(numStreets == 33548);
    check(numTilesWithStreets == 2504);
    check(numUnnamed == 0);
    check(numOutside == 0);
    check(classCounts
          == std::map<RoadClass, int> {{RoadClass::Street, 16703},
                                       {RoadClass::Highway, 1791},
                                       {RoadClass::Bridge, 2250},
                                       {RoadClass::Tunnel, 234},
                                       {RoadClass::Path, 9578},
                                       {RoadClass::StepStreet, 251},
                                       {RoadClass::Driveway, 138},
                                       {RoadClass::Ramp, 2553},
                                       {RoadClass::Alley, 50}});
    check(directionCounts
          == std::map<TravelDirection, int> {{TravelDirection::BothWays, 15919},
                                             {TravelDirection::StartToEnd, 9915},
                                             {TravelDirection::EndToStart, 7714}});
};

auto tTrafficLanes = test("WholeCity/everyTrafficLaneLoads") = []
{
    auto lanes = std::map<int, TrafficLane> {};
    auto nodes = std::set<int> {};
    auto numLanes = 0;
    auto numStalls = 0;
    auto numCrosstown = 0;
    auto numSignals = 0;
    auto numOutside = 0;

    for (auto& tile: TileArchive::embedded().loadAll())
    {
        for (auto& lane: tile.trafficLanes)
        {
            ++numLanes;
            numStalls += lane.stalls.size();
            numCrosstown += lane.isCrosstown;
            numSignals += lane.hasSignal;
            numOutside += !isInside(lane.path[0], tile.key);

            if (lane.node)
                nodes.insert(*lane.node);

            lanes[lane.id] = lane;
        }
    }

    auto numLastLanes = 0;
    auto numMissingNext = 0;
    auto widestGap = 0.f;

    for (auto& [id, lane]: lanes)
    {
        if (!lane.next)
        {
            ++numLastLanes;
            continue;
        }

        auto next = lanes.find(*lane.next);

        if (next == lanes.end())
        {
            ++numMissingNext;
            continue;
        }

        auto end = lane.path.back();
        auto start = next->second.path[0];
        widestGap =
            std::max(widestGap, std::hypot(end.x - start.x, end.z - start.z));
    }

    check(numLanes == 16021);
    check((int) lanes.size() == numLanes);
    check(numStalls == 13332);
    check(numCrosstown == 8728);
    check(numSignals == 7453);
    check((int) nodes.size() == 4239);
    check(numOutside == 0);
    check(numLastLanes == 2255);
    check(numMissingNext == 23);
    check(widestGap < 0.1f);
};

int toDecimetres(float metres)
{
    return (int) std::lround(metres * 10.f);
}

// Blendi rounds each segment to a whole decimetre before adding.
int pathDecimetres(const SidewalkSection& section)
{
    auto total = 0;

    for (auto index = 1; index < section.path.size(); ++index)
    {
        auto from = section.path[index - 1];
        auto to = section.path[index];
        auto dx = toDecimetres(to.x) - toDecimetres(from.x);
        auto dz = toDecimetres(to.z) - toDecimetres(from.z);
        total += (int) std::lround(std::hypot((double) dx, (double) dz));
    }

    return total;
}

auto tSidewalks = test("WholeCity/everySidewalkSectionLoads") = []
{
    // The sections of each route by where they start, in decimetres.
    auto routes = std::map<int, std::map<int, SidewalkSection>> {};
    auto numSections = 0;

    for (auto& tile: TileArchive::embedded().loadAll())
    {
        for (auto& section: tile.sidewalks)
        {
            ++numSections;
            routes[section.route][toDecimetres(section.start)] = section;
        }
    }

    auto numDistinctStarts = 0;
    auto numLoops = 0;
    auto numDisagreeing = 0;
    auto numWithGaps = 0;
    auto totalMetres = 0.0;
    auto stoppingShort = std::set<int> {};

    for (auto& [route, sections]: routes)
    {
        auto& first = sections.begin()->second;
        auto position = 0;
        auto hasGap = false;

        for (auto& [start, section]: sections)
        {
            numDisagreeing += section.routeLength != first.routeLength
                              || section.isLoop != first.isLoop;
            hasGap = hasGap || start != position;
            position = start + pathDecimetres(section);
        }

        numDistinctStarts += (int) sections.size();
        numLoops += first.isLoop;
        numWithGaps += hasGap;
        totalMetres += first.routeLength;

        if (position != toDecimetres(first.routeLength))
            stoppingShort.insert(route);
    }

    check(numSections == 12849);
    check(numDistinctStarts == numSections);
    check((int) routes.size() == 7168);
    check(numLoops == 234);
    check(numDisagreeing == 0);
    check(numWithGaps == 21);
    check(std::lround(totalMetres) == 1063694);
    check(stoppingShort == std::set<int> {31011, 33401, 33486});
};

auto tFurniture = test("WholeCity/everyPieceOfFurnitureLoads") = []
{
    auto counts = std::map<FurnitureKind, int> {};
    auto ruleCounts = std::map<ParkingRule, int> {};
    auto signalCountsByHeads = std::map<int, int> {};
    auto numFurniture = 0;
    auto numLampsWithBlades = 0;
    auto numAudibleSignals = 0;
    auto numSignalsWithPlateFlags = 0;
    auto numExitOnlySubways = 0;
    auto numOutside = 0;

    for (auto& tile: TileArchive::embedded().loadAll())
    {
        for (auto& furniture: tile.furniture)
        {
            ++numFurniture;
            ++counts[furniture.kind];
            numOutside += !isInside(furniture.position, tile.key);

            if (auto* lamp = std::get_if<StreetLamp>(&furniture.detail))
            {
                numLampsWithBlades += lamp->blades.has_value();

                if (lamp->sign)
                    ++ruleCounts[lamp->sign->rule];
            }

            if (auto* signal = std::get_if<SignalPole>(&furniture.detail))
            {
                ++signalCountsByHeads[signal->headYaws.size()];
                numAudibleSignals += signal->isAudible;
                numSignalsWithPlateFlags += signal->plateFlags != 0;
            }

            if (auto* subway = std::get_if<SubwayEntrance>(&furniture.detail))
                numExitOnlySubways += !subway->isEntry;
        }
    }

    check(numFurniture == 48564);
    check(numOutside == 0);
    check(counts
          == std::map<FurnitureKind, int> {{FurnitureKind::Hydrant, 12342},
                                           {FurnitureKind::Rack, 9156},
                                           {FurnitureKind::Signal, 8640},
                                           {FurnitureKind::Lamp, 7511},
                                           {FurnitureKind::Bin, 7358},
                                           {FurnitureKind::PhoneKiosk, 1203},
                                           {FurnitureKind::Bench, 821},
                                           {FurnitureKind::BusShelter, 742},
                                           {FurnitureKind::SubwayStairs, 527},
                                           {FurnitureKind::Newsstand, 235},
                                           {FurnitureKind::SubwayElevator, 29}});

    // Together, the 3,586 signs.
    check(ruleCounts
          == std::map<ParkingRule, int> {{ParkingRule::NoParking, 2849},
                                         {ParkingRule::NoStanding, 573},
                                         {ParkingRule::NoStopping, 164}});
    check(signalCountsByHeads
          == std::map<int, int> {{0, 1027}, {1, 4650}, {2, 2963}});
    check(numLampsWithBlades == 217);
    check(numAudibleSignals == 2045);
    check(numSignalsWithPlateFlags == 140);
    check(numExitOnlySubways == 20);
};

auto tAmenities = test("WholeCity/everyAmenityLoads") = []
{
    auto counts = std::map<AmenityKind, int> {};
    auto numAmenities = 0;
    auto numOutside = 0;

    for (auto& tile: TileArchive::embedded().loadAll())
    {
        for (auto& amenity: tile.amenities)
        {
            ++numAmenities;
            ++counts[amenity.kind];
            numOutside += !isInside(amenity.position, tile.key);
        }
    }

    check(numAmenities == 1408);
    check(numOutside == 0);
    check(counts
          == std::map<AmenityKind, int> {{AmenityKind::Bench, 419},
                                         {AmenityKind::HandballCourt, 247},
                                         {AmenityKind::Playground, 237},
                                         {AmenityKind::BasketballCourt, 192},
                                         {AmenityKind::BaseballField, 110},
                                         {AmenityKind::TennisCourt, 64},
                                         {AmenityKind::HalfBasketballCourt, 47},
                                         {AmenityKind::SoccerField, 30},
                                         {AmenityKind::VolleyballCourt, 25},
                                         {AmenityKind::Pool, 24},
                                         {AmenityKind::FootballField, 10},
                                         {AmenityKind::HockeyRink, 3}});
};
} // namespace WholeCityTests
