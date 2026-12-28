#include <blendiny/World/AvenueLanesReader.h>
#include <blendiny/World/SohoLanes.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <cmath>
#include <set>

using namespace nano;

namespace SohoLanesTests
{
using namespace blendiny::World;
using LanesById = std::map<int, TrafficLane>;

constexpr auto widestGap = 0.5f;
constexpr auto laneThatTurnsIntoCanalStreet = 93204;

LanesById lanesById(const eacp::Vector<Tile>& tiles)
{
    auto lanes = LanesById {};

    for (auto& tile: tiles)
        for (auto& lane: tile.trafficLanes)
            lanes[lane.id] = lane;

    return lanes;
}

struct Joined
{
    eacp::Vector<Tile> tiles = TileArchive::embedded().loadAll();
    LanesById archived = lanesById(tiles);
    LanesById all = lanesById(laneTilesWithSoho(tiles));
    SohoLanes soho = SohoLanes::create();
};

const Joined& joined()
{
    static const auto instance = Joined {};
    return instance;
}

float gapBetween(const TrafficLane& from, const TrafficLane& to)
{
    auto end = from.path.back();
    auto start = to.path.front();
    return std::hypot(start.x - end.x, start.z - end.z);
}

auto tLeadIn = test("SohoLanes/lanesOfTheTilesLeadIntoEveryStreet") = []
{
    auto& [tiles, archived, all, soho] = joined();
    check(soho.entries.size() == 10);

    for (auto [from, to]: soho.entries)
    {
        check(archived.contains(from));
        check(!archived.contains(archived.at(from).next.value_or(0)));
        check(all.at(from).next == to);
        check(gapBetween(all.at(from), all.at(to)) < widestGap);
    }
};

auto tLeadOut = test("SohoLanes/everyLaneGoesOnWithoutAGap") = []
{
    auto& [tiles, archived, all, soho] = joined();
    auto numExits = 0;

    for (auto& lane: soho.lanes)
    {
        if (lane.id == laneThatTurnsIntoCanalStreet)
            continue;

        check(lane.next && all.contains(*lane.next));

        auto& next = all.at(*lane.next);
        numExits += archived.contains(next.id);
        check(gapBetween(lane, next) < widestGap);

        if (gapBetween(lane, next) > 0.01f)
            eacp::LOG("Lanes ",
                      lane.id,
                      " and ",
                      next.id,
                      " are ",
                      gapBetween(lane, next),
                      " m apart");
    }

    check(numExits == 10);
};

auto tNoMerges = test("SohoLanes/noTwoLanesLeadIntoOne") = []
{
    auto continued = std::set<int> {};

    for (auto& [id, lane]: joined().all)
        if (lane.next)
            check(continued.insert(*lane.next).second);
};

auto tKept = test("SohoLanes/theTilesKeepTheirLanes") = []
{
    auto& [tiles, archived, all, soho] = joined();
    check(all.size() == archived.size() + soho.lanes.size());

    for (auto& [id, lane]: archived)
        check(all.at(id).path == lane.path
              && (all.at(id).next == lane.next || soho.entries.contains(id)));
};

bool hasStallAt(int laneId, PointXZ position, std::optional<int> shell)
{
    for (auto& stall: joined().all.at(laneId).stalls)
        if (std::hypot(stall.position.x - position.x, stall.position.z - position.z)
                < 0.001f
            && stall.shell == shell)
            return true;

    return false;
}

auto tStalls = test("SohoLanes/stallsStandWhereBlendiHasThem") = []
{
    constexpr auto van = 5;
    constexpr auto loadingTruck = 13;

    check(hasStallAt(93001, {-129.9061f, -317.346f}, van));
    check(hasStallAt(93001, {-117.5229f, -317.3544f}, {}));
    check(hasStallAt(93103, {-142.5729f, -292.6053f}, {}));
    check(hasStallAt(93801, {152.4985f, -230.4026f}, loadingTruck));
};

auto tAdded = test("SohoLanes/sideLanesFollowEachOtherWithoutAGap") = []
{
    auto& tiles = joined().tiles;
    auto before = embeddedAvenueLanes(tiles);
    auto lanes = avenueLanesWithSoho(before, tiles);
    auto byId = std::map<int, ExtraLane> {};

    for (auto& extra: lanes.extraLanes)
        byId[extra.id()] = extra;

    // Eight and seven on Broadway, and five each way on Canal Street.
    constexpr auto numAdded = 8 + 7 + 2 * 5;
    check(lanes.extraLanes.size() == before.extraLanes.size() + numAdded);
    check((int) byId.size() == lanes.extraLanes.size());

    for (auto index = before.extraLanes.size(); index < lanes.extraLanes.size();
         ++index)
    {
        auto& extra = lanes.extraLanes[index];

        if (!extra.next)
            continue;

        auto end = extra.path.back();
        auto start = byId.at(*extra.next).path.front();
        check(std::hypot(start.x - end.x, start.z - end.z) < widestGap);
    }
};
} // namespace SohoLanesTests
