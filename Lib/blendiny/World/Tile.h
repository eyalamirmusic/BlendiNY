#pragma once

#include "Points.h"

#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace blendiny::World
{
struct TileKey
{
    static constexpr auto sizeInMetres = 160;

    // From Blendi's spelling, such as "-5_2".
    static std::optional<TileKey> parse(std::string_view name);

    std::string name() const;

    // The corner with the lowest x and z.
    PointXZ origin() const;

    auto operator<=>(const TileKey&) const = default;

    int i = 0;
    int j = 0;
};

// One surveyed part of a roof: it rises from start to top, both in metres.
struct RoofSection
{
    float top = 0.f;
    float start = 0.f;
    Ring outline;
    eacp::Vector<Ring> holes;
};

// Lengths are in metres, points in world space.
struct Building
{
    // New York City's Building Identification Number.
    int bin = 0;

    float height = 0.f;
    float groundStoreyHeight = 0.f;
    int floors = 0;
    int type = 0;
    int paletteVariant = 0;
    int yearBuilt = 0;
    int landUse = 0;
    std::string buildingClass;
    std::string address;
    std::string style;
    std::string material;

    Ring outline;
    eacp::Vector<Ring> holes;

    // One per outline edge: an index into CityPlan::streetNames, or negative for
    // a wall that faces no street.
    eacp::Vector<int> edgeStreets;

    std::optional<eacp::Vector<RoofSection>> roofSurvey;
};

struct GroundLayer
{
    // Blendi's surface code, 0 to 11.
    int surface = 0;

    // Relative to the tile's origin, which keeps them exact to the centimetre.
    eacp::Vector<PointXZ> points;

    // Into points: three per triangle, and two per edge that drops as a kerb.
    eacp::Vector<std::uint32_t> triangleIndices;
    eacp::Vector<std::uint32_t> skirtIndices;
};

struct Tile
{
    TileKey key;
    eacp::Vector<Building> buildings;
    eacp::Vector<GroundLayer> ground;
};
} // namespace blendiny::World
