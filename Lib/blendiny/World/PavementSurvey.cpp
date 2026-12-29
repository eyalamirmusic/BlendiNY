// The records' layout is ported from city/pavement.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
#include "PavementSurvey.h"

#include "Errors.h"
#include "LittleEndian.h"
#include "Zlib.h"

#include <algorithm>

namespace blendiny::World
{
namespace
{
constexpr auto pavementMagic = std::uint32_t {0x32305257};
constexpr auto pavementMagicSize = 4;
constexpr auto pavementKeySize = 2;
constexpr auto pointsPerTileSide = PavementSurvey::spacesPerTile + 1;
constexpr auto bytesPerSurveyedTile = 328;
constexpr auto numSurveyedTiles = 2033;

// Keys count along x first.
constexpr auto keysPerRow = 64;
constexpr auto firstKeyI = -32;
constexpr auto firstKeyJ = -128;

TileKey surveyedTileAt(GameData::Bytes records, int offset)
{
    auto key = (int) readLittleEndian16(records, offset);
    return {key % keysPerRow + firstKeyI, key / keysPerRow + firstKeyJ};
}
} // namespace

PavementSurvey PavementSurvey::parse(GameData::Bytes records)
{
    if (records.size() < pavementMagicSize + bytesPerSurveyedTile
        || readLittleEndian32(records, 0) != pavementMagic
        || (records.size() - pavementMagicSize) % bytesPerSurveyedTile != 0)
        throw std::runtime_error("this is no pavement survey");

    auto first = surveyedTileAt(records, pavementMagicSize);
    auto last = first;

    auto forEachTile = [&](auto&& work)
    {
        for (auto offset = pavementMagicSize; offset < records.size();
             offset += bytesPerSurveyedTile)
            work(surveyedTileAt(records, offset), offset + pavementKeySize);
    };

    forEachTile(
        [&](TileKey key, int)
        {
            first = {std::min(first.i, key.i), std::min(first.j, key.j)};
            last = {std::max(last.i, key.i), std::max(last.j, key.j)};
        });

    auto survey = PavementSurvey {};
    survey.columns = (last.i - first.i + 1) * spacesPerTile + 1;
    survey.rows = (last.j - first.j + 1) * spacesPerTile + 1;
    survey.origin = first.origin();
    survey.ageAndWear.resize(survey.columns * survey.rows, unsurveyed);

    forEachTile(
        [&](TileKey key, int offset)
        {
            auto column = (key.i - first.i) * spacesPerTile;
            auto row = (key.j - first.j) * spacesPerTile;

            for (auto z = 0; z < pointsPerTileSide; ++z)
                for (auto x = 0; x < pointsPerTileSide; ++x)
                    survey.ageAndWear[(row + z) * survey.columns + column + x] =
                        records[offset + z * pointsPerTileSide + x];
        });

    return survey;
}

PavementSurvey PavementSurvey::embedded()
{
    constexpr auto inflatedSize =
        pavementMagicSize + numSurveyedTiles * bytesPerSurveyedTile;

    return withContext("data/wearing.bin",
                       [&]
                       {
                           auto records = inflateZlib(
                               GameData::get("data/wearing.bin"), inflatedSize);
                           return parse({records.data(), records.size()});
                       });
}

std::uint8_t PavementSurvey::at(int column, int row) const
{
    if (column < 0 || row < 0 || column >= columns || row >= rows)
        return unsurveyed;

    return ageAndWear[row * columns + column];
}
} // namespace blendiny::World
