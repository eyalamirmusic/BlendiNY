#pragma once

#include <blendiny/World/Tile.h>

#include <cstdint>
#include <map>
#include <optional>
#include <string_view>

namespace blendiny::Shapes
{
struct SrgbColour
{
    bool operator==(const SrgbColour&) const = default;

    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;
};

// Blendi's per-building styles, by BIN. Only their tints are used so far.
class StyleTable
{
public:
    // From the base64 text inside Blendi's city/style.js. Throws
    // std::runtime_error when malformed.
    explicit StyleTable(std::string_view base64);

    static StyleTable embedded();

    int size() const;

    // Empty when the building has no entry, or one that names no tint.
    std::optional<int> tintOf(int bin) const;

private:
    std::map<int, std::uint32_t> styles;
};

// Of the vertical strips of windows on a landmark. The same as Render::StripStyle.
enum class StripStyle : std::uint8_t
{
    redFrames,
    ribbedSpandrels,
    darkSpandrels,
    marbleSpandrels
};

// What the walls of one building have in common.
struct BuildingLook
{
    bool operator==(const BuildingLook&) const = default;

    // 0 to 65535. Drives all variety, and is not unique.
    int seed = 0;

    // Blendi's wall type, 0 to 9.
    int type = 0;

    // 0 to 31, into the palette. On a curtain wall (type 7), 0 to 10 are special
    // coatings instead.
    int tint = 0;

    // 0 to 7: the glass of a curtain wall.
    int finish = 0;

    // A row of exposedWalls(), counted from 1, or 0 for none.
    int exception = 0;

    StripStyle strips = StripStyle::redFrames;
};

// A building whose party walls have windows where they rise above a neighbour.
// Heights are in metres above the start of the wall's first storey.
struct ExposedWalls
{
    int bin = 0;
    float exposedAbove = 0.f;

    // For walls whose normal has a negative z.
    float exposedAboveFacingNorth = 0.f;
};

eacp::Span<const ExposedWalls> exposedWalls();

// The building's own type, unless Blendi's envelope table replaces it.
int wallTypeOf(const World::Building& building);

BuildingLook lookOf(const World::Building& building, const StyleTable& styles);

// For the buildings of sohoBuildings(), whose data has no wall type. The type is
// this project's choice, not Blendi's.
BuildingLook sohoLookOf(const World::Building& building);

// For drawing a building's walls in one flat colour.
SrgbColour wallColourOf(const BuildingLook& look);
} // namespace blendiny::Shapes
