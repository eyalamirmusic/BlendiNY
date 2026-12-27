#include "Terrain.h"

#include "LittleEndian.h"

#include <stdexcept>

namespace blendiny::World
{
namespace
{
constexpr auto reliefHeaderSize = 24;
constexpr auto reliefMagic = std::uint32_t {0x31594e43};
constexpr auto bytesPerSample = 2;

int readHeaderField(GameData::Bytes relief, int index)
{
    return (int) readLittleEndian32(relief, index * 4);
}
} // namespace

Terrain::Terrain(GameData::Bytes relief)
{
    if (relief.size() < reliefHeaderSize)
        throw std::runtime_error("relief.bin is truncated");

    if (readLittleEndian32(relief, 0) != reliefMagic)
        throw std::runtime_error("relief.bin does not start with CNY1");

    corner.x = (float) readHeaderField(relief, 1);
    corner.z = (float) readHeaderField(relief, 2);
    columns = readHeaderField(relief, 3);
    rows = readHeaderField(relief, 4);
    sampleSpacing = (float) readHeaderField(relief, 5);

    if (columns < 2 || rows < 2 || sampleSpacing <= 0.f)
        throw std::runtime_error("relief.bin describes an empty grid");

    auto numSamples = (relief.size() - reliefHeaderSize) / bytesPerSample;

    if (relief.size() % bytesPerSample != 0
        || (std::int64_t) columns * rows != numSamples)
        throw std::runtime_error("relief.bin's size does not match its grid");

    centimetres.reserve(numSamples);

    for (auto index = 0; index < numSamples; ++index)
        centimetres.add((std::int16_t) readLittleEndian16(
            relief, reliefHeaderSize + index * bytesPerSample));
}

Terrain Terrain::embedded()
{
    return Terrain {GameData::get("data/relief.bin")};
}

float Terrain::sample(int column, int row) const
{
    return (float) centimetres[row * columns + column] / 100.f;
}

float Terrain::heightAt(PointXZ point) const
{
    auto u = (point.x - corner.x) / sampleSpacing;
    auto v = (point.z - corner.z) / sampleSpacing;

    auto isInside =
        u >= 0.f && v >= 0.f && u < (float) (columns - 1) && v < (float) (rows - 1);

    if (!isInside)
        return 0.f;

    auto column = (int) u;
    auto row = (int) v;
    auto s = u - (float) column;
    auto t = v - (float) row;

    auto alongX = sample(column + 1, row);
    auto alongZ = sample(column, row + 1);

    if (s + t <= 1.f)
        return sample(column, row) * (1.f - s - t) + alongX * s + alongZ * t;

    return sample(column + 1, row + 1) * (s + t - 1.f) + alongZ * (1.f - s)
           + alongX * (1.f - t);
}
} // namespace blendiny::World
