#pragma once

#include "Points.h"

#include <cstdint>
#include <string_view>

namespace blendiny::World
{
// The values are Blendi's labels.
enum class FarPointKind
{
    ShoreTop = 0,
    ShoreBottom = 1,

    // On a 142 m grid. It dips below the shore's flat top where there is no hill.
    Relief = 2
};

struct FarPoint
{
    bool operator==(const FarPoint&) const = default;

    PointXZ position;
    float height = 0.f;
    FarPointKind kind = FarPointKind::ShoreTop;
};

// How a building steps in towards its top. The values are Blendi's codes.
enum class FarForm
{
    Plain = 0,
    Podium = 1,
    RoofPlant = 2,
    SteppedTower = 3,
    WideBase = 4,
    ShiftedFloors = 5
};

// A box fitted to a building.
struct FarBuilding
{
    PointXZ position;
    float ground = 0.f;

    // From `ground` to the roof.
    float height = 0.f;
    float width = 0.f;
    float depth = 0.f;

    // Radians about Y.
    float rotation = 0.f;

    // Blendi's paint code, below numFarPaints.
    int paint = 0;
    FarForm form = FarForm::Plain;
};

constexpr auto numFarPaints = 8;

// Part of a building near the water, with its surveyed outline.
struct WaterfrontBlock
{
    Ring outline;
    float bottom = 0.f;
    float top = 0.f;

    // Blendi's material code, below numWaterfrontMaterials.
    int material = 0;

    // Varies the shade between buildings.
    std::uint8_t seed = 0;
};

constexpr auto numWaterfrontMaterials = 14;

// What lies across the rivers: Brooklyn, Queens, the Bronx and New Jersey. In
// world metres, heights above sea level.
struct FarLand
{
    // From the text of horizon.json. Throws std::runtime_error when malformed.
    static FarLand parse(std::string_view json);
    static FarLand embedded();

    eacp::Vector<FarPoint> points;

    // Three per triangle, into `points`. Wound either way.
    eacp::Vector<std::uint32_t> triangleIndices;

    // Without those that `waterfront` replaces.
    eacp::Vector<FarBuilding> buildings;
    eacp::Vector<WaterfrontBlock> waterfront;

    // Groups of trees in the file, which are not read.
    int numTreeGroups = 0;
};
} // namespace blendiny::World
