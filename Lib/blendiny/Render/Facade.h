#pragma once

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
struct WallFields;
struct BuildingFields;
struct BuildingRecord;

// Of BuildingRecord::type.
constexpr auto warehouse = 0u;
constexpr auto tenement = 1u;
constexpr auto rowHouse = 2u;
constexpr auto loft = 3u;
constexpr auto olderOffice = 4u;
constexpr auto apartments = 5u;
constexpr auto midCenturyOffice = 6u;
constexpr auto curtainWall = 7u;
constexpr auto civic = 8u;
constexpr auto utility = 9u;

// Of the storey's height. The glass below it is opaque.
constexpr auto curtainWallTransom = 0.279f;

// How a wall divides into storeys and bays. The same all over the wall, and in
// metres.
struct FacadeLayout
{
    eacp::GPU::Float width;
    eacp::GPU::Float rise;

    // 0 on a wall that starts above the ground storey.
    eacp::GPU::Float groundStorey;
    eacp::GPU::Float upperStorey;

    // Where the highest storey ends.
    eacp::GPU::Float storeysTop;

    eacp::GPU::Float bayWidth;
};

// The opening in the middle of every bay, as shares of the bay's width and of the
// storey's height. A blank wall has a width of 0.
struct FacadeOpening
{
    eacp::GPU::Float width;
    eacp::GPU::Float sill;
    eacp::GPU::Float head;
};

// Where a pixel is on its wall. Lengths are in metres.
struct FacadePlace
{
    // From the wall's first point and the foot of its first storey. Negative below
    // the ground storey, but never on a wall without one.
    eacp::GPU::Float along;
    eacp::GPU::Float up;

    // How much of the wall the pixel covers.
    eacp::GPU::Float pixelWidth;
    eacp::GPU::Float pixelHeight;

    eacp::GPU::Bool isGroundStorey;

    // Counted from 0 on this wall; the ground storey is row -1.
    eacp::GPU::Float column;
    eacp::GPU::Float row;

    // From the middle of the bay and the foot of the storey.
    eacp::GPU::Float acrossBay;
    eacp::GPU::Float upStorey;

    eacp::GPU::Float storeyHeight;
};

// FacadeLayout::bayWidth, for shapes that have to stand between the windows.
float bayWidthOf(float wallWidth, bool isOpenSide, const BuildingRecord& building);

// Of either stage.
FacadeLayout facadeLayoutOf(const WallFields& wall, const BuildingFields& building);
FacadeOpening facadeOpeningOf(const WallFields& wall,
                              const BuildingFields& building);

// Party walls and slivers, which have no openings.
eacp::GPU::Bool isBlankWall(const WallFields& wall);

// Mid-century offices whose windows join into bands.
eacp::GPU::Bool isRibbon(const BuildingFields& building);

// Of the fragment stage only.
FacadePlace facadePlaceOf(const FacadeLayout& layout,
                          const eacp::GPU::Float& along,
                          const eacp::GPU::Float& up);

// The share of the pixel below the ground storey, 0 to 1.
eacp::GPU::Float foundationCoverage(const FacadeLayout& layout,
                                    const FacadePlace& place);
} // namespace blendiny::Render
