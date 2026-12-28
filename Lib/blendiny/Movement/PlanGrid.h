#pragma once

#include "PlanVector.h"

#include <eacp/Core/Utils/Containers.h>

#include <algorithm>
#include <cstdint>

namespace blendiny::Movement
{
// Things that stand still, found by where they are. An Item has a `centre()` and a
// `reach()`, the radius of a circle around it. Safe to query from several threads
// at once.
template <typename Item>
class PlanGrid
{
public:
    PlanGrid() = default;

    explicit PlanGrid(const eacp::Vector<Item>& itemsToSort)
    {
        if (itemsToSort.empty())
            return;

        auto first = itemsToSort.front().centre();
        west = first.x;
        north = first.z;
        auto east = west;
        auto south = north;

        for (auto& item: itemsToSort)
        {
            auto [x, z] = item.centre();
            west = std::min(west, x);
            east = std::max(east, x);
            north = std::min(north, z);
            south = std::max(south, z);
            longestReach = std::max(longestReach, item.reach());
        }

        columns = cellsToCover(east - west);
        rows = cellsToCover(south - north);
        cellStarts.resize(columns * rows + 1);

        for (auto& item: itemsToSort)
            ++cellStarts[cellOf(item) + 1];

        for (auto cell = 0; cell < columns * rows; ++cell)
            cellStarts[cell + 1] += cellStarts[cell];

        auto sorted = eacp::Vector<const Item*> {};
        sorted.resize(itemsToSort.size());
        auto nextSlots = cellStarts;

        for (auto& item: itemsToSort)
            sorted[(int) nextSlots[cellOf(item)]++] = &item;

        items.reserve(sorted.size());

        for (auto* item: sorted)
            items.add(*item);
    }

    int size() const { return items.size(); }

    // Visits the items whose circle meets this one.
    template <typename Visitor>
    void forEachWithin(PlanVector centre, double radius, Visitor&& visit) const
    {
        if (items.empty())
            return;

        auto farthest = radius + longestReach;
        auto firstColumn = columnOf(centre.x - farthest);
        auto lastColumn = columnOf(centre.x + farthest);
        auto lastRow = rowOf(centre.z + farthest);

        for (auto row = rowOf(centre.z - farthest); row <= lastRow; ++row)
        {
            auto first = (int) cellStarts[row * columns + firstColumn];
            auto end = (int) cellStarts[row * columns + lastColumn + 1];

            for (auto index = first; index < end; ++index)
            {
                auto& item = items[index];
                auto [itemX, itemZ] = item.centre();
                auto x = centre.x - itemX;
                auto z = centre.z - itemZ;
                auto meeting = radius + item.reach();

                if (x * x + z * z <= meeting * meeting)
                    visit(item);
            }
        }
    }

private:
    static constexpr auto cellSize = 32.0;

    static int cellsToCover(double length) { return (int) (length / cellSize) + 1; }

    static int cellAlong(double position, double gridStart, int numCells)
    {
        auto cell = (position - gridStart) / cellSize;
        return (int) std::clamp(cell, 0.0, (double) (numCells - 1));
    }

    int columnOf(double x) const { return cellAlong(x, west, columns); }
    int rowOf(double z) const { return cellAlong(z, north, rows); }

    int cellOf(const Item& item) const
    {
        auto [x, z] = item.centre();
        return rowOf(z) * columns + columnOf(x);
    }

    double west = 0.0;
    double north = 0.0;
    int columns = 0;
    int rows = 0;
    double longestReach = 0.0;

    // Sorted by the cell their centre is in: cell n has those from cellStarts[n] up
    // to cellStarts[n + 1].
    eacp::Vector<Item> items;
    eacp::Vector<std::uint32_t> cellStarts;
};
} // namespace blendiny::Movement
