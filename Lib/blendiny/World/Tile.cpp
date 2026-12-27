#include "Tile.h"

#include <eacp/Core/Utils/Strings.h>

namespace blendiny::World
{
std::optional<TileKey> TileKey::parse(std::string_view name)
{
    auto separator = name.find('_');

    if (separator == std::string_view::npos)
        return {};

    auto i = eacp::Strings::tryParseInt(name.substr(0, separator));
    auto j = eacp::Strings::tryParseInt(name.substr(separator + 1));

    if (!i || !j)
        return {};

    return TileKey {*i, *j};
}

std::string TileKey::name() const
{
    return std::to_string(i) + "_" + std::to_string(j);
}

PointXZ TileKey::origin() const
{
    return {(float) i * sizeInMetres, (float) j * sizeInMetres};
}
} // namespace blendiny::World
