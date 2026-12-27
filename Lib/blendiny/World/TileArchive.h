#pragma once

#include "Tile.h"

#include <blendiny/GameData/GameData.h>

#include <map>

namespace blendiny::World
{
struct PackedRange
{
    bool operator==(const PackedRange&) const = default;

    int offset = 0;
    int length = 0;
};

// The city's tiles, compressed until loaded. The const members are safe to call
// from several threads at once; everything throws std::runtime_error naming the
// tile or file at fault.
class TileArchive
{
public:
    // `packToUse` is viewed, and must outlive the archive.
    TileArchive(std::string_view indexJson, GameData::Bytes packToUse);

    static TileArchive embedded();

    // In ascending order of i, then j.
    eacp::Vector<TileKey> keys() const;
    PackedRange range(TileKey key) const;

    Tile load(TileKey key) const;

    // In the order of keys(). Decodes on the shared thread pool and blocks until
    // done.
    eacp::Vector<Tile> loadAll() const;

private:
    GameData::Bytes pack;
    std::map<TileKey, PackedRange> ranges;
};
} // namespace blendiny::World
