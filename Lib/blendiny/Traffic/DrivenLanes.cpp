#include "DrivenLanes.h"

#include "RoadLegs.h"

#include <algorithm>
#include <map>
#include <set>

namespace blendiny::Traffic
{
namespace
{
void apply(const World::LaneRule& rule, World::TrafficLane& lane)
{
    if (rule.isStraightened)
        lane.path = {World::PointXZ {lane.path.front()},
                     World::PointXZ {lane.path.back()}};

    if (rule.end)
    {
        lane.node = rule.end->node;
        lane.stopDistance = rule.end->stopDistance;
    }

    if (rule.next)
        lane.next = rule.next;

    if (!rule.path.empty())
        lane.path = rule.path;

    auto stalls = eacp::Vector<World::ParkingStall> {};

    for (auto index = 0; index < lane.stalls.size(); ++index)
        if (!rule.removesStall(index))
            stalls.add(lane.stalls[index]);

    lane.stalls = std::move(stalls);
}

template <typename Element>
std::map<int, const Element*> byLane(const eacp::Vector<Element>& elements)
{
    auto found = std::map<int, const Element*> {};

    for (auto& element: elements)
        found[element.lane] = &element;

    return found;
}

// The archive ends its lanes at SoHo, whose own lanes have ids from here on.
bool leadsIntoSoho(const World::TrafficLane& lane)
{
    constexpr auto firstLaneOfSoho = 93000;
    return lane.next && *lane.next >= firstLaneOfSoho;
}

// Adds the extra lanes that lead somewhere.
class ExtraLanePicker
{
public:
    ExtraLanePicker(const World::AvenueLanes& avenueLanes,
                    eacp::Vector<DrivenLane>& lanesToExtend)
        : lanes(lanesToExtend)
    {
        for (auto index = 0; index < lanes.size(); ++index)
            mainLanes[lanes[index].lane.id] = index;

        for (auto& extra: avenueLanes.extraLanes)
            if (!extra.isForBuses())
                extraLanes[extra.id()] = &extra;

        for (auto& corner: avenueLanes.corners)
            if (extraLanes.contains(corner.lane) && mainLanes.contains(corner.next))
                corners[corner.lane] = &corner;
    }

    void pick()
    {
        auto picked = eacp::Vector<const World::ExtraLane*> {};
        auto followed = std::set<int> {};

        for (auto& [id, extra]: extraLanes)
        {
            if (!leadsSomewhere(*extra))
                continue;

            picked.add(extra);

            if (extra->next)
                followed.insert(*extra->next);
        }

        for (auto* extra: picked)
        {
            auto driven = besideMainLane(*extra);

            if (auto corner = corners.find(extra->id()); corner != corners.end())
                driven.corner = *corner->second;
            else if (!extra->next && !endsWithItsMainLane(*extra))
                driven.mergesInto = mergeTargetOf(*extra);

            // Nothing ever drives on a merge that no lane leads to.
            if (!driven.mergesInto || followed.contains(extra->id()))
                lanes.add(driven);
        }
    }

private:
    bool leadsSomewhere(const World::ExtraLane& first) const
    {
        auto* last = &first;

        for (auto count = 0; last->next; ++count)
        {
            auto next = extraLanes.find(*last->next);

            if (next == extraLanes.end() || !mainLanes.contains(last->mainLane)
                || count > (int) extraLanes.size())
                return false;

            last = next->second;
        }

        return mainLanes.contains(last->mainLane)
               && (corners.contains(last->id()) || endsWithItsMainLane(*last)
                   || mergeTargetOf(*last));
    }

    bool endsWithItsMainLane(const World::ExtraLane& last) const
    {
        return !leadsOn(lanes[mainLanes.at(last.mainLane)]);
    }

    // The lane next to it on the side of the main lane, if there is room to merge.
    std::optional<int> mergeTargetOf(const World::ExtraLane& last) const
    {
        constexpr auto slotsPerSide = 2;
        auto road = roadFrom(besideMainLane(last));

        if (last.slot <= slotsPerSide)
        {
            auto& main = lanes[mainLanes.at(last.mainLane)];
            auto fits =
                leadsOn(main) && !main.corner && canMoveOver(road, roadFrom(main));
            return fits ? std::optional {last.mainLane} : std::nullopt;
        }

        auto between = extraLanes.find(
            World::ExtraLane::idFor(last.mainLane, last.slot - slotsPerSide));

        if (between == extraLanes.end() || !between->second->next
            || !leadsSomewhere(*between->second)
            || !canMoveOver(road, roadFrom(besideMainLane(*between->second))))
            return {};

        return between->first;
    }

    bool leadsOn(const DrivenLane& driven) const
    {
        return driven.corner
               || (driven.lane.next && mainLanes.contains(*driven.lane.next));
    }

    DrivenLane besideMainLane(const World::ExtraLane& extra) const
    {
        auto driven = lanes[mainLanes.at(extra.mainLane)];
        driven.corner = {};
        driven.lane.id = extra.id();
        driven.lane.next = extra.next;
        driven.lane.path = extra.path;
        driven.lane.stalls.clear();
        return driven;
    }

    eacp::Vector<DrivenLane>& lanes;
    std::map<int, int> mainLanes;
    std::map<int, const World::ExtraLane*> extraLanes;
    std::map<int, const World::LaneCorner*> corners;
};

// Adds a twin to each lane that forks.
void addTwins(const World::AvenueLanes& avenueLanes, eacp::Vector<DrivenLane>& lanes)
{
    for (auto& fork: avenueLanes.forks)
    {
        auto isForked = [&](const DrivenLane& driven)
        { return driven.lane.id == fork.lane; };

        auto found = std::ranges::find_if(lanes, isForked);

        if (found == lanes.end())
            continue;

        auto twin = *found;
        twin.lane.id = fork.twinId();
        twin.lane.next = fork.next;
        twin.lane.stalls.clear();
        lanes.add(twin);
    }
}
} // namespace

eacp::Vector<DrivenLane> drivenLanesOf(const eacp::Vector<World::Tile>& tiles,
                                       const World::AvenueLanes& avenueLanes)
{
    auto rules = byLane(avenueLanes.rules);
    auto corners = byLane(avenueLanes.corners);
    auto lanes = eacp::Vector<DrivenLane> {};
    auto ids = std::set<int> {};

    for (auto& tile: tiles)
    {
        for (auto& lane: tile.trafficLanes)
        {
            auto rule = rules.find(lane.id);

            if (rule != rules.end() && rule->second->isClosed)
                continue;

            auto& driven = lanes.create();
            driven.lane = lane;
            driven.tile = tile.key;
            driven.mainLane = lane.id;
            ids.insert(lane.id);

            if (rule != rules.end())
                apply(*rule->second, driven.lane);
        }
    }

    for (auto& driven: lanes)
    {
        auto corner = corners.find(driven.lane.id);

        if (corner != corners.end() && ids.contains(corner->second->next)
            && !leadsIntoSoho(driven.lane))
            driven.corner = *corner->second;
    }

    ExtraLanePicker {avenueLanes, lanes}.pick();
    addTwins(avenueLanes, lanes);

    return lanes;
}
} // namespace blendiny::Traffic
