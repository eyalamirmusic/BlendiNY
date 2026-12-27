#include "TileArchive.h"

#include "Errors.h"
#include "JsonFields.h"
#include "TileDecoder.h"

#include <eacp/Core/Threads/ThreadPool.h>

#include <exception>

namespace blendiny::World
{
namespace
{
TileKey readTileKey(const std::string& name)
{
    if (auto key = TileKey::parse(name))
        return *key;

    throw std::runtime_error("'" + name + "' is not a tile key");
}

PackedRange readPackedRange(const Miro::JSON& row, int packSize)
{
    requireLength(row, 2, "the range");
    auto range = PackedRange {readInt(row[0]), readInt(row[1])};

    if (range.offset < 0 || range.length < 0 || range.offset > packSize
        || range.length > packSize - range.offset)
        throw std::runtime_error("the range lies outside the pack");

    return range;
}
} // namespace

TileArchive::TileArchive(std::string_view indexJson, GameData::Bytes packToUse)
    : pack(packToUse)
{
    withContext("world index",
                [&]
                {
                    auto index = Miro::Json::parse(indexJson);

                    for (auto& [name, row]: index.asObject())
                        ranges[readTileKey(name)] = withContext(
                            "tile " + name,
                            [&] { return readPackedRange(row, pack.size()); });
                });
}

TileArchive TileArchive::embedded()
{
    return {asText(GameData::get("data/world-index.json")),
            GameData::get("data/world.pak")};
}

eacp::Vector<TileKey> TileArchive::keys() const
{
    auto result = eacp::Vector<TileKey> {};
    result.reserve((int) ranges.size());

    for (auto& [key, range]: ranges)
        result.add(key);

    return result;
}

PackedRange TileArchive::range(TileKey key) const
{
    auto found = ranges.find(key);

    if (found == ranges.end())
        throw std::runtime_error("there is no tile " + key.name());

    return found->second;
}

Tile TileArchive::load(TileKey key) const
{
    auto [offset, length] = range(key);
    return decodeTile(key, {pack.data() + offset, length});
}

eacp::Vector<Tile> TileArchive::loadAll() const
{
    auto tileKeys = keys();
    auto tiles = eacp::Vector<Tile>(tileKeys.size());
    auto errors = eacp::Vector<std::exception_ptr>(tileKeys.size());
    auto group = eacp::Threads::TaskGroup {};

    for (auto index = 0; index < tileKeys.size(); ++index)
    {
        auto loadOne = [&, index]
        {
            try
            {
                tiles[index] = load(tileKeys[index]);
            }
            catch (...)
            {
                errors[index] = std::current_exception();
            }
        };

        if (!group.submit(loadOne))
            throw std::runtime_error("the thread pool is stopping");
    }

    group.wait();

    for (auto& error: errors)
        if (error)
            std::rethrow_exception(error);

    return tiles;
}
} // namespace blendiny::World
