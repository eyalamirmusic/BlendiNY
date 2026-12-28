#include "Footprints.h"

#include <algorithm>

namespace blendiny::Movement
{
using World::PointXZ;

namespace
{
constexpr auto cellSize = 16.f;

int cellAlong(float position, float gridStart, int numCells)
{
    auto cell = (position - gridStart) / cellSize;
    return (int) std::clamp(cell, 0.f, (float) (numCells - 1));
}

int cellsToCover(float length)
{
    return (int) (length / cellSize) + 1;
}

bool crossesRayTowardsPositiveX(PointXZ from, PointXZ to, PointXZ point)
{
    if ((from.z > point.z) == (to.z > point.z))
        return false;

    auto alongEdge = (point.z - from.z) / (to.z - from.z);
    return point.x - from.x < (to.x - from.x) * alongEdge;
}
} // namespace

bool isInside(const World::Ring& ring, PointXZ point)
{
    if (ring.empty())
        return false;

    auto inside = false;
    auto previous = ring.back();

    for (auto corner: ring)
    {
        if (crossesRayTowardsPositiveX(previous, corner, point))
            inside = !inside;

        previous = corner;
    }

    return inside;
}

PlanBounds PlanBounds::of(const World::Ring& ring)
{
    if (ring.empty())
        return {};

    auto bounds = PlanBounds {ring.front(), ring.front()};

    for (auto corner: ring)
        bounds = bounds.joinedWith({corner, corner});

    return bounds;
}

bool PlanBounds::contains(PointXZ point, float margin) const
{
    return point.x >= lowest.x - margin && point.x <= highest.x + margin
           && point.z >= lowest.z - margin && point.z <= highest.z + margin;
}

PlanBounds PlanBounds::joinedWith(const PlanBounds& other) const
{
    return {{std::min(lowest.x, other.lowest.x), std::min(lowest.z, other.lowest.z)},
            {std::max(highest.x, other.highest.x),
             std::max(highest.z, other.highest.z)}};
}

Footprint::Footprint(const World::Building& building)
    : bin(building.bin)
    , outline(building.outline)
    , holes(building.holes)
    , bounds(PlanBounds::of(building.outline))
    , blocksRoads(building.blocksRoads)
{
}

bool Footprint::contains(PointXZ point) const
{
    auto isAround = [&](const World::Ring& ring) { return isInside(ring, point); };

    return bounds.contains(point) && isAround(outline)
           && std::ranges::none_of(holes, isAround);
}

Footprints::Footprints(eacp::Span<const World::Tile> tiles,
                       eacp::Span<const World::Building> untiledBuildings)
{
    auto numBuildings = untiledBuildings.size();

    for (auto& tile: tiles)
        numBuildings += tile.buildings.size();

    buildings.reserve(numBuildings);

    for (auto& tile: tiles)
        for (auto& building: tile.buildings)
            add(building);

    for (auto& building: untiledBuildings)
        add(building);

    if (buildings.empty())
        return;

    measureGrid();
    fillGrid();
}

void Footprints::add(const World::Building& building)
{
    if (!building.outline.empty())
        buildings.create(building);
}

void Footprints::measureGrid()
{
    cityBounds = buildings.front().bounds;

    for (auto& building: buildings)
        cityBounds = cityBounds.joinedWith(building.bounds);

    columns = cellsToCover(cityBounds.highest.x - cityBounds.lowest.x);
    rows = cellsToCover(cityBounds.highest.z - cityBounds.lowest.z);
}

void Footprints::fillGrid()
{
    cellStarts.resize(columns * rows + 1);

    for (auto& building: buildings)
        forEachCell(building.bounds, [&](int cell) { ++cellStarts[cell + 1]; });

    for (auto cell = 0; cell < columns * rows; ++cell)
        cellStarts[cell + 1] += cellStarts[cell];

    cellBuildings.resize((int) cellStarts.back());
    auto nextSlots = cellStarts;

    for (auto index = 0; index < buildings.size(); ++index)
    {
        auto addToCell = [&](int cell)
        { cellBuildings[(int) nextSlots[cell]++] = (std::uint32_t) index; };

        forEachCell(buildings[index].bounds, addToCell);
    }
}

Footprints::CellRange Footprints::cellsTouching(const PlanBounds& area) const
{
    return {cellAlong(area.lowest.x, cityBounds.lowest.x, columns),
            cellAlong(area.highest.x, cityBounds.lowest.x, columns),
            cellAlong(area.lowest.z, cityBounds.lowest.z, rows),
            cellAlong(area.highest.z, cityBounds.lowest.z, rows)};
}

template <typename Visitor>
void Footprints::forEachCell(const PlanBounds& area, Visitor&& visit) const
{
    auto range = cellsTouching(area);

    for (auto row = range.firstRow; row <= range.lastRow; ++row)
        for (auto column = range.firstColumn; column <= range.lastColumn; ++column)
            visit(row * columns + column);
}

eacp::Span<const std::uint32_t> Footprints::buildingsInCell(int cell) const
{
    auto start = (int) cellStarts[cell];
    auto end = (int) cellStarts[cell + 1];

    return {cellBuildings.getVector().data() + start, end - start};
}

template <typename Condition>
bool Footprints::anyInCellOf(PointXZ point, Condition&& condition) const
{
    if (buildings.empty() || !cityBounds.contains(point))
        return false;

    auto column = cellAlong(point.x, cityBounds.lowest.x, columns);
    auto row = cellAlong(point.z, cityBounds.lowest.z, rows);

    return std::ranges::any_of(buildingsInCell(row * columns + column),
                               [&](std::uint32_t index)
                               { return condition(buildings[(int) index]); });
}

bool Footprints::contains(PointXZ point) const
{
    return anyInCellOf(
        point, [&](const Footprint& building) { return building.contains(point); });
}

bool Footprints::blocksRoadAt(PointXZ point) const
{
    return anyInCellOf(point,
                       [&](const Footprint& building)
                       { return building.blocksRoads && building.contains(point); });
}

eacp::Vector<const Footprint*> Footprints::buildingsNear(PointXZ point,
                                                         float radius) const
{
    auto found = eacp::Vector<const Footprint*> {};

    if (buildings.empty() || !cityBounds.contains(point, radius))
        return found;

    auto addNearby = [&](int cell)
    {
        for (auto index: buildingsInCell(cell))
        {
            auto& building = buildings[(int) index];

            if (building.bounds.contains(point, radius))
                found.add(&building);
        }
    };

    forEachCell(
        {{point.x - radius, point.z - radius}, {point.x + radius, point.z + radius}},
        addNearby);

    std::ranges::sort(found);
    auto repeats = std::ranges::unique(found);
    found.erase(repeats.begin(), repeats.end());

    return found;
}
} // namespace blendiny::Movement
