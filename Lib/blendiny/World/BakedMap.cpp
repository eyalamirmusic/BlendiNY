// The headers' layout is ported from Manhattan's main.js, Copyright (c) 2026 Blendi,
// under the MIT License. See THIRD_PARTY.md.

#include "BakedMap.h"

#include "Errors.h"
#include "LittleEndian.h"
#include "Zlib.h"

#include <bit>
#include <cmath>

namespace blendiny::World
{
namespace
{
constexpr auto roofHeightsMagic = std::uint32_t {0x31594b53};
constexpr auto shadowHeightsMagic = std::uint32_t {0x314e5553};
constexpr auto bouncedLightMagic = std::uint32_t {0x314c4452};

constexpr auto heightsHeaderSize = 24;
constexpr auto bouncedLightHeaderSize = 32;

// Keeps every size below within an int.
constexpr auto mostTexelsPerSide = std::uint32_t {16384};

BakedMapKind kindOf(std::uint32_t magic)
{
    switch (magic)
    {
        case roofHeightsMagic:
            return BakedMapKind::RoofHeights;
        case shadowHeightsMagic:
            return BakedMapKind::ShadowHeights;
        case bouncedLightMagic:
            return BakedMapKind::BouncedLight;
        default:
            throw std::runtime_error("this is no baked map");
    }
}

int headerSizeOf(BakedMapKind kind)
{
    return kind == BakedMapKind::BouncedLight ? bouncedLightHeaderSize
                                              : heightsHeaderSize;
}

int readSide(GameData::Bytes file, int offset)
{
    auto side = readLittleEndian32(file, offset);

    if (side == 0 || side > mostTexelsPerSide)
        throw std::runtime_error("a side cannot have " + std::to_string(side)
                                 + " texels");

    return (int) side;
}

float readFinite(GameData::Bytes file, int offset)
{
    auto value = std::bit_cast<float>(readLittleEndian32(file, offset));

    if (!std::isfinite(value))
        throw std::runtime_error("the header holds a number that is not finite");

    return value;
}

BakedGrid readGrid(GameData::Bytes file)
{
    if (file.size() < heightsHeaderSize)
        throw std::runtime_error("the header is truncated");

    auto grid = BakedGrid {};
    grid.kind = kindOf(readLittleEndian32(file, 0));

    if (file.size() < headerSizeOf(grid.kind))
        throw std::runtime_error("the header is truncated");

    grid.columns = readSide(file, 4);
    grid.rows = readSide(file, 8);
    grid.origin = {readFinite(file, 12), readFinite(file, 16)};
    grid.cellSize = readFinite(file, 20);

    if (grid.kind == BakedMapKind::BouncedLight)
        grid.scale = readFinite(file, 24);

    if (grid.columns % grid.numSlices() != 0)
        throw std::runtime_error("the slices differ in width");

    if (grid.cellSize <= 0.f)
        throw std::runtime_error("the cells have no size");

    return grid;
}

BakedMap embeddedMap(const std::string& name, BakedMapKind kind)
{
    return withContext(name,
                       [&]
                       {
                           auto map = BakedMap::decode(GameData::get(name));

                           if (map.grid.kind != kind)
                               throw std::runtime_error("this is another map");

                           return map;
                       });
}
} // namespace

int BakedGrid::numSlices() const
{
    return kind == BakedMapKind::BouncedLight ? 3 : 1;
}

int BakedGrid::bytesPerTexel() const
{
    return kind == BakedMapKind::BouncedLight ? 4 : 1;
}

PointXZ BakedGrid::extent() const
{
    return {(float) columns * cellSize, (float) rows * cellSize};
}

BakedMap BakedMap::decode(GameData::Bytes file)
{
    auto grid = readGrid(file);
    auto headerSize = headerSizeOf(grid.kind);
    auto stream =
        GameData::Bytes {file.data() + headerSize, file.size() - headerSize};

    return {grid,
            inflateZlib(stream, grid.columns * grid.rows * grid.bytesPerTexel())};
}

BakedMap BakedMap::embeddedRoofHeights()
{
    return embeddedMap("data/airmap.bin", BakedMapKind::RoofHeights);
}

BakedMap BakedMap::embeddedBouncedLight()
{
    return embeddedMap("data/radiance.bin", BakedMapKind::BouncedLight);
}
} // namespace blendiny::World
