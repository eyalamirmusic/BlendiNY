#pragma once

#include "ActiveRoads.h"
#include "Fleet.h"
#include "LaneRandom.h"
#include "PlayerCar.h"
#include "Viewer.h"

#include <map>
#include <span>

namespace blendiny::Traffic
{
// Decides which roads have traffic, and which vehicles appear and vanish. The same
// calls always give the same vehicles.
class Dispatch
{
public:
    static constexpr auto standardReach = 325.0;

    // Views the graph, which must outlive it. No road is active until the first
    // update. The reach is how far from the viewer roads become active, in metres.
    explicit Dispatch(const RoadGraph& graph, double reachToUse = standardReach);

    // Call before the vehicles move, with the seconds since the last call. New ones
    // are at the end of the fleet, have travelled 0 m and drive at cruising speed,
    // even just behind another or before a red light: whoever moves them brakes.
    // Mover: leave a vehicle past its road's end when it has no active successor,
    // and call Fleet::updateRoads(). Vehicles vanish along with their junction holds.
    // None appears on the player's car or just ahead of it, or where an obstacle is.
    void update(Fleet& fleet,
                const Viewer& viewer,
                double seconds,
                const std::optional<PlayerCar>& playerCar = {},
                std::span<const PlayerCar> obstacles = {});

    const ActiveRoads& getActiveRoads() const { return activeRoads; }

private:
    class Arrivals;

    struct TileRoads
    {
        eacp::Vector<RoadIndex> roads;
        bool isActive = false;
    };

    struct Supply
    {
        LaneRandom random;
        bool needsFirstFill = false;

        // A source feeds the roads after it with new vehicles.
        bool isSource = false;
        double nextArrival = 0.0;
    };

    void removeFinished(Fleet& fleet) const;
    void removeFromInactiveRoads(Fleet& fleet) const;

    bool updateActiveRoads(World::PointXZ viewer);
    void setActive(TileRoads& tile, bool shouldBeActive);

    void updateSupplies(Arrivals& arrivals);
    void updateSupply(RoadIndex road, Arrivals& arrivals);
    void fill(RoadIndex road, double metresAhead, Arrivals& arrivals);

    void feedFrom(RoadIndex source, Arrivals& arrivals);
    std::optional<RoadPlace> findEntry(RoadIndex source) const;

    ActiveRoads activeRoads;
    double reach;
    std::map<World::TileKey, TileRoads> tiles;
    eacp::Vector<Supply> supplies;
    eacp::Vector<RoadIndex> sources;
    double elapsed = 0.0;
};
} // namespace blendiny::Traffic
