#pragma once

#include <blendiny/World/Tile.h>

#include <cstdint>

namespace blendiny::Movement
{
// Even-odd, so the ring's winding does not matter.
bool isInside(const World::Ring& ring, World::PointXZ point);

struct PlanBounds
{
    static PlanBounds of(const World::Ring& ring);

    // Whether the point is inside once every side has moved out by `margin`.
    bool contains(World::PointXZ point, float margin = 0.f) const;

    PlanBounds joinedWith(const PlanBounds& other) const;

    World::PointXZ lowest;
    World::PointXZ highest;
};

// The walls of one building, in world metres.
struct Footprint
{
    explicit Footprint(const World::Building& building);

    // False in a courtyard.
    bool contains(World::PointXZ point) const;

    // New York City's Building Identification Number.
    int bin = 0;

    World::Ring outline;
    eacp::Vector<World::Ring> holes;
    PlanBounds bounds;
    bool blocksRoads = false;
};

// Every building's walls, found by where they stand rather than by tile. Owns
// copies, so the tiles can go once it is built. Safe to query from several
// threads at once.
class Footprints
{
public:
    // `untiledBuildings` are those no tile holds, such as SoHo's.
    explicit Footprints(eacp::Span<const World::Tile> tiles,
                        eacp::Span<const World::Building> untiledBuildings = {});

    // Whether any building covers the point; a courtyard is not covered.
    bool contains(World::PointXZ point) const;

    // The same, but only of the buildings that no road passes under.
    bool blocksRoadAt(World::PointXZ point) const;

    // Those whose bounds, grown by `radius`, contain the point, in the order they
    // were given. The pointers live as long as this object.
    eacp::Vector<const Footprint*> buildingsNear(World::PointXZ point,
                                                 float radius) const;

private:
    struct CellRange
    {
        int firstColumn = 0;
        int lastColumn = 0;
        int firstRow = 0;
        int lastRow = 0;
    };

    void add(const World::Building& building);
    void measureGrid();
    void fillGrid();

    CellRange cellsTouching(const PlanBounds& area) const;
    eacp::Span<const std::uint32_t> buildingsInCell(int cell) const;

    template <typename Visitor>
    void forEachCell(const PlanBounds& area, Visitor&& visit) const;

    template <typename Condition>
    bool anyInCellOf(World::PointXZ point, Condition&& condition) const;

    eacp::Vector<Footprint> buildings;
    PlanBounds cityBounds;
    int columns = 0;
    int rows = 0;

    // Cell n lists cellBuildings from cellStarts[n] up to cellStarts[n + 1].
    eacp::Vector<std::uint32_t> cellStarts;
    eacp::Vector<std::uint32_t> cellBuildings;
};
} // namespace blendiny::Movement
