#pragma once

#include <blendiny/World/Tile.h>

#include <cmath>
#include <map>

namespace blendiny::City
{
// Things that stand somewhere in the city, for finding those close to a point.
template <typename Item>
class NearbyItems
{
public:
    // Every item this close is found, and some that are further away.
    static constexpr auto reach = (float) World::TileKey::sizeInMetres;

    void add(World::PointXZ place, const Item& item)
    {
        itemsByTile[tileAround(place)].add(item);
    }

    template <typename Visitor>
    void visitAround(World::PointXZ place, Visitor&& visit) const
    {
        const auto [column, row] = tileAround(place);

        for (auto i = column - 1; i <= column + 1; ++i)
        {
            for (auto j = row - 1; j <= row + 1; ++j)
            {
                const auto found = itemsByTile.find({i, j});

                if (found == itemsByTile.end())
                    continue;

                for (const auto& item: found->second)
                    visit(item);
            }
        }
    }

private:
    static World::TileKey tileAround(World::PointXZ place)
    {
        return {(int) std::floor(place.x / reach),
                (int) std::floor(place.z / reach)};
    }

    std::map<World::TileKey, eacp::Vector<Item>> itemsByTile;
};
} // namespace blendiny::City
