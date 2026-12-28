#include "GroundStorey.h"

#include "FacadeFilter.h"
#include "WallShader.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
Bool isHousing(const BuildingFields& building)
{
    auto type = building.type();
    return type == tenement || type == rowHouse || type == apartments;
}

// Stays inside the bay and the storey, however small they are. Sill and head are
// shares of the storey's height.
FacadeOpening openingOf(const FacadeLayout& layout,
                        const Float& width,
                        const Float& sill,
                        const Float& head)
{
    constexpr auto narrowest = 0.16f;
    constexpr auto leastWall = 0.044f;
    constexpr auto lowest = 0.12f;
    constexpr auto lowestStorey = 0.01f;

    auto metresWide =
        clamp(width * layout.bayWidth, narrowest, layout.bayWidth - leastWall);
    auto lowestHead = sill + lowest / max(layout.groundStorey, lowestStorey);

    auto opening = FacadeOpening {};
    opening.width = metresWide / layout.bayWidth;
    opening.sill = min(sill, 1.f);
    opening.head = min(max(head, lowestHead), 1.f);

    return opening;
}

// `front` and `entrance` are 0 or 1. The entrance is a front too.
BayDesign groundBay(const BuildingFields& building,
                    const FacadeLayout& layout,
                    const WindowDesign& upperWindow,
                    const Float& front,
                    const Float& entrance)
{
    // Shares of the bay's width and of the storey's height.
    constexpr auto homeWidth = 0.52f;
    constexpr auto homeSill = 0.245f;
    constexpr auto homeHead = 0.795f;
    constexpr auto frontWidth = 0.811f;
    constexpr auto frontHead = 0.793f;

    // Metres.
    constexpr auto shopSill = 0.205f;
    constexpr auto entranceSill = 0.025f;
    constexpr auto homeRelief = 0.24f;
    constexpr auto frontRelief = 0.27f;
    constexpr auto transomBar = 0.047f;
    constexpr auto lowestStorey = 0.01f;

    // Of the opening's height.
    constexpr auto transomAt = 0.766f;

    auto frontSill = mix(shopSill, entranceSill, entrance)
                     / max(layout.groundStorey, lowestStorey);
    auto homePanes = select(building.type() == apartments, 2.f, 1.f);

    auto bay = BayDesign {};
    bay.opening = openingOf(layout,
                            mix(homeWidth, frontWidth, front),
                            mix(homeSill, frontSill, front),
                            mix(homeHead, frontHead, front));

    bay.window = upperWindow;
    bay.window.relief = mix(homeRelief, frontRelief, front);
    bay.window.panesAcross = mix(homePanes, 1.f + entrance, front);
    bay.window.extraBarAt = transomAt * front;
    bay.window.extraBar = transomBar * front;

    return bay;
}
} // namespace

GroundStorey groundStoreyOf(const BuildingFields& building,
                            const FacadeLayout& layout)
{
    auto numBays = toUInt(floor(layout.width / layout.bayWidth + 0.5f));

    auto ground = GroundStorey {};
    ground.entranceColumn = toFloat(building.seed % max(numBays, 1u));
    ground.usualIsFront = select(isHousing(building), 0.f, 1.f);
    ground.usualIsEntrance = select(building.type() == civic, 1.f, 0.f);

    return ground;
}

GroundShares groundSharesOf(const FacadeLayout& layout,
                            const FacadeOpening& upperOpening,
                            const GroundStorey& ground,
                            const FacadePlace& place)
{
    auto inEntranceBay = [&](const Float& along)
    {
        return clamp(
            along - ground.entranceColumn * layout.bayWidth, 0.f, layout.bayWidth);
    };
    auto inGroundStorey = [&](const Float& up)
    { return clamp(up, 0.f, layout.groundStorey); };

    auto entrance = spanAcross(layout, place).average(inEntranceBay);
    auto storey = spanUpwards(layout, place).average(inGroundStorey);

    auto isEntrance = select(place.column == ground.entranceColumn, 1.f, 0.f);
    auto isGround = select(place.isGroundStorey, 1.f, 0.f);

    auto shares = GroundShares {};
    shares.storey = select(upperOpening.width > 0.f, storey, 0.f);
    shares.front = max(entrance, ground.usualIsFront);
    shares.drawnStorey = mix(isGround, storey, outgrowsStorey(place));
    shares.drawnEntrance = max(mix(isEntrance, entrance, outgrowsBay(layout, place)),
                               ground.usualIsEntrance);
    shares.drawnFront = max(shares.drawnEntrance, ground.usualIsFront);

    return shares;
}

BayDesign bayDesignOf(const BuildingFields& building,
                      const FacadeLayout& layout,
                      const BayDesign& upper,
                      const GroundShares& shares)
{
    auto atGround = groundBay(
        building, layout, upper.window, shares.drawnFront, shares.drawnEntrance);

    auto mixed = [&](const Float& above, const Float& below)
    { return mix(above, below, shares.drawnStorey); };

    auto bay = upper;
    bay.opening.width = select(upper.opening.width > 0.f,
                               mixed(upper.opening.width, atGround.opening.width),
                               0.f);
    bay.opening.sill = mixed(upper.opening.sill, atGround.opening.sill);
    bay.opening.head = mixed(upper.opening.head, atGround.opening.head);

    bay.window.relief = mixed(upper.window.relief, atGround.window.relief);
    bay.window.panesAcross =
        mixed(upper.window.panesAcross, atGround.window.panesAcross);
    bay.window.panesUp = mix(upper.window.panesUp, 1.f, shares.drawnStorey);
    bay.window.extraBarAt =
        mixed(upper.window.extraBarAt, atGround.window.extraBarAt);
    bay.window.extraBar = mixed(upper.window.extraBar, atGround.window.extraBar);
    bay.window.divider =
        select(shares.drawnStorey < 0.5f, upper.window.divider, 0.f);

    return bay;
}

Float groundTrimShare(const BuildingFields& building, const GroundShares& shares)
{
    constexpr auto aroundFronts = 0.68f;
    constexpr auto aroundHomes = 0.24f;

    auto type = building.type();

    return select(type == curtainWall || type == utility,
                  0.f,
                  shares.fronts() * aroundFronts + shares.homes() * aroundHomes);
}

Float frontReflectance(const BuildingFields& building)
{
    constexpr auto garageDoor = 0.032f;
    constexpr auto shopWindow = 0.134f;

    return select(building.type() == utility, garageDoor, shopWindow);
}
} // namespace blendiny::Render
