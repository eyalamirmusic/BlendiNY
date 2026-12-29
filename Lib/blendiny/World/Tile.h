#pragma once

#include "Amenity.h"
#include "Furniture.h"
#include "Points.h"
#include "RoadMarking.h"
#include "SidewalkSection.h"
#include "StreetSegment.h"
#include "TrafficLane.h"
#include "Tree.h"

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

    // One per outline edge: an index into CityPlan::streetNames, -1 for an open
    // side that faces no street, or -2 for a wall against a neighbour.
    eacp::Vector<int> edgeStreets;

    std::optional<eacp::Vector<RoofSection>> roofSurvey;

    // Whether it stands on whatever road it covers. Other buildings have the road
    // pass under them.
    bool blocksRoads = false;
};

struct GroundLayer
{
    // Always the value of a Surface: see Surface.h.
    int surface = 0;

    // Asphalt to everything but the eye.
    bool isCobbled = false;

    // A sidewalk like any other to everything but the eye.
    bool isSohoStone = false;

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
    eacp::Vector<RoadMarking> roadMarkings;
    eacp::Vector<Tree> trees;
    eacp::Vector<StreetSegment> streets;
    eacp::Vector<TrafficLane> trafficLanes;
    eacp::Vector<SidewalkSection> sidewalks;
    eacp::Vector<Furniture> furniture;
    eacp::Vector<Amenity> amenities;
};
} // namespace blendiny::World
