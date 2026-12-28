#include "Trim.h"

#include "FacadeFilter.h"
#include "WallShader.h"

#include <numbers>

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
constexpr auto beltHeight = 0.224f;

constexpr auto lintelHeight = 0.205f;
constexpr auto ledgeHeight = 0.118f;

// Beyond each side of the opening.
constexpr auto lintelOverhang = 0.13f;

constexpr auto keystoneHeight = 0.262f;
constexpr auto keystoneHalfWidth = 0.11f;

// Of a pixel, for divisions.
constexpr auto smallestShare = 0.0001f;

constexpr auto beltBrightness = 1.154f;
constexpr auto surroundBrightness = 0.92f;
constexpr auto lintelBrightness = 1.02f;
constexpr auto ledgeBrightness = 1.13f;

// 1 where the pixel's opening is arched, or how many of its openings are once it
// outgrows a storey.
Float archedShare(const BuildingFields& building,
                  const FacadeLayout& layout,
                  const GroundShares& ground,
                  const FacadePlace& place)
{
    auto topFoot = layout.storeysTop - layout.upperStorey;
    auto inTopStorey = [&](const Float& up)
    { return clamp(up - topFoot, 0.f, layout.upperStorey); };

    constexpr auto rounding = 0.004f;
    auto isTop = select(place.up >= topFoot - rounding, 1.f, 0.f);
    auto top = mix(isTop,
                   spanUpwards(layout, place).average(inTopStorey),
                   outgrowsStorey(place));

    auto isArcaded = building.seed % 5u == 1u;
    return max(select(isArcaded, 1.f, top), ground.drawnStorey);
}

// Stretches along one axis, each at the same place in every repeat. One for each
// component of the vector.
template <typename Vector>
struct Stretches
{
    Vector lengthsBefore(const Float& distance) const
    {
        auto repeats = floor(distance / pitch);
        auto intoRepeat = distance - repeats * pitch;
        auto size = to - from;

        return size * repeats + clamp(intoRepeat - from, 0.f, size);
    }

    Float pitch;
    Vector from;
    Vector to;
};

Stretches<Float4> inMiddleOfBay(const FacadeLayout& layout, const Float4& halfWidths)
{
    auto middle = layout.bayWidth * 0.5f;
    return {layout.bayWidth, middle - halfWidths, middle + halfWidths};
}
} // namespace

Bool hasDressedOpenings(const BuildingFields& building)
{
    auto type = building.type();
    return type != curtainWall && type != utility && !isRibbon(building);
}

TrimDesign trimDesignOf(const BuildingFields& building,
                        const FacadeLayout& layout,
                        const FacadeOpening& opening,
                        const GroundShares& ground,
                        const FacadePlace& place)
{
    constexpr auto groundSurround = 0.16f;
    constexpr auto squareKeystone = 0.86f;
    constexpr auto squareKeystoneBrightness = 1.13f;
    constexpr auto crownBrightness = 1.185f;
    constexpr auto spandrelMetal = 0.81f;
    constexpr auto mostOfWidth = 0.42f;
    constexpr auto mostOfHeight = 0.3f;

    auto type = building.type();
    auto hasOpenings = select(opening.width > 0.f, 1.f, 0.f);
    auto isFramed = select(hasDressedOpenings(building), hasOpenings, 0.f);
    auto isUpper = hasOpenings * (1.f - ground.drawnStorey);

    auto design = TrimDesign {};
    auto pierWidth = valueOfType(type,
                                 {0.155f,
                                  0.127f,
                                  0.127f,
                                  0.155f,
                                  0.25f,
                                  0.127f,
                                  0.127f,
                                  0.127f,
                                  0.127f,
                                  0.127f});
    auto isMostlyUpper = ground.drawnStorey < 0.5f;
    design.pierWidth = select(isMostlyUpper, pierWidth, 0.f);
    design.beltHeight = select(isMostlyUpper, beltHeight, 0.f);
    auto order = valueOfType(
        type, {0.43f, 0.15f, 0.15f, 1.f, 0.86f, 0.15f, 0.57f, 0.f, 0.88f, 0.f});
    design.order = order * isUpper;

    auto surroundWidth = valueOfType(type,
                                     {0.072f,
                                      0.115f,
                                      0.115f,
                                      0.072f,
                                      0.072f,
                                      0.072f,
                                      0.072f,
                                      0.072f,
                                      0.115f,
                                      0.072f});
    design.surroundWidth = mix(surroundWidth, groundSurround, ground.drawnStorey);
    design.surround =
        valueOfType(type,
                    {0.8f, 0.61f, 0.8f, 0.8f, 0.35f, 0.35f, 0.35f, 0.f, 0.8f, 0.f})
        * isFramed;

    auto curve = valueOfType(
        type, {0.44f, 0.f, 0.44f, 0.75f, 0.44f, 0.f, 0.f, 0.f, 0.96f, 0.f});
    auto arched = select(
        curve > 0.f, archedShare(building, layout, ground, place) * isFramed, 0.f);
    design.archRise =
        min(opening.width * layout.bayWidth * mostOfWidth,
            (opening.head - opening.sill) * place.storeyHeight * mostOfHeight)
        * curve * arched;

    auto isHeavilyFramed = design.surround > 0.5f;
    design.lintel =
        select(isHeavilyFramed, 0.91f, 0.32f) * isFramed * (1.f - arched);
    design.ledge = isFramed;

    auto hasKeystone = type == tenement || type == rowHouse || type == olderOffice;
    design.keystone =
        mix(select(hasKeystone, squareKeystone, 0.f), 1.f, arched) * isFramed;
    design.keystoneBrightness =
        mix(squareKeystoneBrightness, crownBrightness, arched);

    auto hasMetal = type == olderOffice && building.seed % 5u <= 2u;
    design.metal = select(hasMetal, spandrelMetal * isUpper, 0.f);

    return design;
}

Float archCorners(const FacadeLayout& layout,
                  const FacadeOpening& opening,
                  const TrimDesign& design,
                  const FacadePlace& place)
{
    constexpr auto narrowest = 0.01f;
    constexpr auto cutFromCorners = 2.f - std::numbers::pi_v<float> / 2.f;
    constexpr auto steepestRoot = 0.05f;

    auto halfWidth = max(opening.width * layout.bayWidth * 0.5f, narrowest);
    auto top = opening.head * place.storeyHeight;
    auto& rise = design.archRise;

    auto fromMiddle = abs(place.acrossBay);
    auto withinArch =
        clamp(fromMiddle, 0.f, max(halfWidth - place.pixelWidth * 0.5f, 0.f))
        / halfWidth;
    auto root =
        sqrt(max(1.f - withinArch * withinArch, steepestRoot * steepestRoot));
    auto arc = top - rise * (1.f - root);
    auto steepness = rise * withinArch / (halfWidth * root);

    auto aboveArc = clamp(
        (place.upStorey - arc) / (place.pixelHeight + steepness * place.pixelWidth)
            + 0.5f,
        0.f,
        1.f);
    auto belowTop =
        clamp((top - place.upStorey) / place.pixelHeight + 0.5f, 0.f, 1.f);
    auto inside =
        clamp((halfWidth - fromMiddle) / place.pixelWidth + 0.5f, 0.f, 1.f);

    auto near = max(aboveArc + belowTop - 1.f, 0.f) * inside;
    auto mean =
        rise * halfWidth * cutFromCorners / (layout.bayWidth * place.storeyHeight);

    return mix(near, mean, max(outgrowsBay(layout, place), outgrowsStorey(place)));
}

WindowCoverage behindArch(const WindowCoverage& windows, const Float& corners)
{
    auto seen = max(1.f - corners / max(windows.whole(), smallestShare), 0.f);

    return {windows.sill * seen,
            windows.jamb * seen,
            windows.frame * seen,
            windows.glass * seen,
            windows.acrossOpening,
            windows.upOpening};
}

TrimCoverage trimCoverage(const FacadeLayout& layout,
                          const FacadeOpening& opening,
                          const TrimDesign& design,
                          const Float& corners,
                          const WindowCoverage& windows,
                          const FacadePlace& place)
{
    auto halfBay = layout.bayWidth * 0.5f;
    auto halfOpening = halfBay * opening.width;
    auto betweenPiers = max(halfBay - design.pierWidth, halfOpening);

    auto bay =
        inMiddleOfBay(layout,
                      float4(betweenPiers,
                             min(halfOpening + lintelOverhang, betweenPiers),
                             min(halfOpening + design.surroundWidth, betweenPiers),
                             min(keystoneHalfWidth, halfOpening)));

    auto& height = place.storeyHeight;
    auto sill = opening.sill * height;
    auto head = opening.head * height;
    auto beltTop = min(design.beltHeight, sill);
    auto ledgeFoot = min(max(sill - ledgeHeight, beltTop), sill);

    auto storey = Stretches<Float4> {height,
                                     float4(0.f, ledgeFoot, head, head),
                                     float4(beltTop,
                                            sill,
                                            min(head + lintelHeight, height),
                                            min(head + keystoneHeight, height))};

    auto surroundAboveHead =
        Stretches<Float> {height, head, min(head + design.surroundWidth, height)};

    auto storeys = drawnStoreys(layout, place);
    auto upwards = spanUpwards(layout, place);
    auto averageUp = [&](const auto& stretches)
    {
        return upwards.average(
            [&](const Float& up)
            { return stretches.lengthsBefore(storeys.fromFoot(up)); });
    };

    auto across = spanAcross(layout, place);
    auto wide =
        across.average([&](const Float& along) { return bay.lengthsBefore(along); });
    auto high = averageUp(storey);
    auto overHead = averageUp(surroundAboveHead);

    auto between = wide.x();
    auto lintelWidth = wide.y();
    auto surroundWidth = wide.z();
    auto keystoneWidth = wide.w();
    auto belt = high.x();
    auto ledgeUp = high.y();
    auto lintelUp = high.z();
    auto keystoneUp = high.w();

    auto& order = design.order;
    auto surroundOverHead = design.surround * overHead * (1.f - design.lintel);
    auto lintelOverHead = design.lintel * lintelUp;

    auto pier = (1.f - between) * order;
    auto storeyBelt = between * belt * order;
    auto ledge = lintelWidth * ledgeUp * design.ledge;
    auto surround =
        ((surroundWidth - windows.acrossOpening) * windows.upOpening
         + (surroundWidth - min(surroundWidth, lintelWidth) * design.lintel)
               * overHead
         + corners)
        * design.surround;
    auto lintel = lintelWidth * lintelOverHead;
    auto keystone = keystoneWidth * design.keystone;

    auto coverage = TrimCoverage {};
    coverage.trim = pier + storeyBelt * beltBrightness + ledge * ledgeBrightness
                    + surround * surroundBrightness + lintel * lintelBrightness
                    + keystone
                          * (keystoneUp * design.keystoneBrightness
                             - surroundOverHead * surroundBrightness
                             - lintelOverHead * lintelBrightness);

    auto keystoneOnWall = keystoneUp - surroundOverHead - lintelOverHead;
    auto wall = max(1.f - windows.whole() - pier - storeyBelt - ledge - surround
                        - lintel - keystone * keystoneOnWall,
                    0.f);

    auto besideWindows =
        windows.acrossOpening
            * (1.f - windows.upOpening - belt * order - ledgeUp * design.ledge
               - surroundOverHead - lintelOverHead)
        - keystone * keystoneOnWall + corners * (1.f - design.surround);

    coverage.metal = clamp(besideWindows * design.metal, 0.f, wall);
    coverage.backing = wall - coverage.metal;

    return coverage;
}
} // namespace blendiny::Render
