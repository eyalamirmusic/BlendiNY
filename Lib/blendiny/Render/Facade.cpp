#include "Facade.h"

#include "WallShader.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
struct WindowSchedule
{
    // Shares of the bay's width and of the storey's height.
    float width;
    float sill;
    float head;

    // Metres.
    float bayWidth;
};

constexpr auto schedules = std::array {WindowSchedule {.777f, .185f, .86f, 3.38f},
                                       WindowSchedule {.495f, .196f, .847f, 2.34f},
                                       WindowSchedule {.526f, .172f, .864f, 2.12f},
                                       WindowSchedule {.746f, .147f, .875f, 2.66f},
                                       WindowSchedule {.57f, .19f, .83f, 2.18f},
                                       WindowSchedule {.637f, .224f, .822f, 2.68f},
                                       WindowSchedule {.78f, .23f, .84f, 1.78f},
                                       WindowSchedule {.94f, .075f, .925f, 1.55f},
                                       WindowSchedule {.51f, .173f, .84f, 3.37f},
                                       WindowSchedule {.65f, .39f, .78f, 3.7f}};

constexpr auto partyWall = 0u;
constexpr auto openSide = 1u;

// The bays of an open side are this much wider than those of a street front.
constexpr auto openSideBays = 1.14f;

constexpr auto bayVarieties = 7u;
constexpr auto bayVarietyStep = 0.022f;

Float scheduled(const UInt& type, float WindowSchedule::* member)
{
    auto valueOf = [&](std::size_t index) { return schedules[index].*member; };
    auto value = select(type == 1u, valueOf(1), valueOf(0));

    for (auto index = std::size_t {2}; index < schedules.size(); ++index)
        value = select(type == (unsigned) index, valueOf(index), value);

    return value;
}
} // namespace

float bayWidthOf(float wallWidth, bool isOpenSide, const BuildingRecord& building)
{
    auto variety =
        1.f + ((float) (building.seed % bayVarieties) - 3.f) * bayVarietyStep;
    auto wanted = schedules.at(building.type).bayWidth * variety
                  * (isOpenSide ? openSideBays : 1.f);

    return wallWidth / std::max(std::floor(wallWidth / wanted + 0.5f), 1.f);
}

Bool isRibbon(const BuildingFields& building)
{
    return building.type() == midCenturyOffice && building.seed % 3u == 0u;
}

Bool isBlankWall(const WallFields& wall)
{
    constexpr auto narrowestWithWindows = 1.09f;

    return wall.frontage() == partyWall || wall.width < narrowestWithWindows;
}

FacadeLayout facadeLayoutOf(const WallFields& wall, const BuildingFields& building)
{
    constexpr auto noGroundStorey = 0.01f;
    constexpr auto lowestGroundStorey = 0.25f;
    constexpr auto lowestUpperStorey = 0.18f;

    auto layout = FacadeLayout {};
    layout.width = wall.width;
    layout.rise = wall.rise;

    layout.groundStorey =
        select(wall.firstStorey < noGroundStorey,
               0.f,
               min(wall.rise, max(wall.firstStorey, lowestGroundStorey)));

    auto floors = wall.floors();
    auto upperFloors = max(toFloat(floors) - 1.f, 1.f);
    layout.upperStorey =
        max((wall.rise - layout.groundStorey) / upperFloors, lowestUpperStorey);

    auto hasOnlyGroundStorey = floors <= 1u && layout.groundStorey > 0.f;
    layout.storeysTop = select(hasOnlyGroundStorey, layout.groundStorey, wall.rise);

    auto variety =
        1.f + (toFloat(building.seed % bayVarieties) - 3.f) * bayVarietyStep;
    auto wanted = scheduled(building.type(), &WindowSchedule::bayWidth) * variety
                  * select(wall.frontage() == openSide, openSideBays, 1.f);
    layout.bayWidth = wall.width / max(floor(wall.width / wanted + 0.5f), 1.f);

    return layout;
}

FacadeOpening facadeOpeningOf(const WallFields& wall, const BuildingFields& building)
{
    constexpr auto ribbonWidth = 0.956f;

    auto type = building.type();
    auto width = select(
        isRibbon(building), ribbonWidth, scheduled(type, &WindowSchedule::width));

    auto opening = FacadeOpening {};
    opening.width = select(isBlankWall(wall), 0.f, width);
    opening.sill = scheduled(type, &WindowSchedule::sill);
    opening.head = scheduled(type, &WindowSchedule::head);

    return opening;
}

FacadePlace
    facadePlaceOf(const FacadeLayout& layout, const Float& along, const Float& up)
{
    constexpr auto smallestPixel = 0.005f;
    constexpr auto largestPixel = 24.f;

    auto place = FacadePlace {};
    place.along = along;
    place.up = select(layout.groundStorey > 0.f, up, max(up, 0.f));
    place.pixelWidth = clamp(fwidth(along), smallestPixel, largestPixel);
    place.pixelHeight = clamp(fwidth(up), smallestPixel, largestPixel);

    place.isGroundStorey =
        place.up < layout.groundStorey || layout.storeysTop <= layout.groundStorey;

    auto aboveGroundStorey = place.up - layout.groundStorey;
    auto upperRow = floor(aboveGroundStorey / layout.upperStorey);

    place.column = floor(along / layout.bayWidth);
    place.row = select(place.isGroundStorey, -1.f, upperRow);
    place.acrossBay = along - (place.column + 0.5f) * layout.bayWidth;
    place.upStorey = select(place.isGroundStorey,
                            place.up,
                            aboveGroundStorey - upperRow * layout.upperStorey);
    place.storeyHeight =
        select(place.isGroundStorey, layout.groundStorey, layout.upperStorey);

    return place;
}

Float foundationCoverage(const FacadeLayout& layout, const FacadePlace& place)
{
    auto belowGround = clamp(0.5f - place.up / place.pixelHeight, 0.f, 1.f);
    return select(layout.groundStorey > 0.f, belowGround, 0.f);
}
} // namespace blendiny::Render
