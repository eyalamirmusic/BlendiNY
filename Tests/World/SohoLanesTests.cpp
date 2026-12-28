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
} // namespace SohoLanesTests
