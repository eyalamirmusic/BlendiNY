#include "Window.h"

#include "FacadeFilter.h"
#include "WallShader.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
// Of the window's width.
constexpr auto narrowPart = 0.342f;

// The lengths of the parts of a window, along one axis.
struct PartLengths
{
    static PartLengths from(const Float4& lengths)
    {
        return {lengths.x(), lengths.y(), lengths.z(), lengths.w()};
    }

    Float4 packed() const { return float4(opening, sash, panes, barredPanes); }

    Float opening;
    Float sash;
    Float panes;

    // Of the part of the window that has bars along the other axis.
    Float barredPanes;
};

// One bay or storey, along one axis. Lengths are in metres.
struct WindowAxis
{
    // From the foot of the cell. `distance` is at most the pitch.
    PartLengths lengthsWithin(const Float& distance) const
    {
        auto inSash = clamp(distance, sashFrom, sashTo);

        return {clamp(distance - openFrom, 0.f, openSize),
                inSash - sashFrom,
                panesBefore(inSash) - panesBefore(sashFrom),
                panesBefore(clamp(inSash, barredFrom, barredTo))
                    - panesBefore(clamp(sashFrom, barredFrom, barredTo))};
    }

    Float4 lengthsBefore(const Float& distance) const
    {
        auto repeats = floor(distance / pitch);
        auto intoRepeat = distance - repeats * pitch;

        return lengthsWithin(pitch).packed() * repeats
               + lengthsWithin(intoRepeat).packed();
    }

    void placeSash(const Float& shift, const Float& gap)
    {
        auto openTo = openFrom + openSize;
        auto limited = clamp(shift, -openSize, openSize);

        origin = openFrom + limited;
        sashFrom = clamp(origin + gap, openFrom, openTo);
        sashTo = max(clamp(origin + openSize - gap, openFrom, openTo), sashFrom);
        barredFrom = origin;
        barredTo = origin + openSize;
    }

    void setPanes(const Float& count, const Float& halfBar)
    {
        constexpr auto smallestPitch = 0.001f;

        panePitch = max(openSize / count, smallestPitch);
        bar = halfBar;
    }

    Float panesBefore(const Float& distance) const
    {
        auto intoSash = distance - origin;
        auto paneSize = max(panePitch - 2.f * bar, 0.f);

        return openLengthBefore(intoSash, panePitch, bar, paneSize)
               - clamp(
                   intoSash - extraBarAt * openSize + extraBar, 0.f, extraBar * 2.f);
    }

    Float pitch;
    Float openFrom;
    Float openSize;

    // Where the opening seems to be on the plane of the glass.
    Float origin;

    Float sashFrom;
    Float sashTo;
    Float barredFrom;
    Float barredTo;

    Float panePitch;
    Float bar;
    Float extraBarAt;
    Float extraBar;
};

WindowAxis bayAxis(const FacadeLayout& layout,
                   const FacadeOpening& opening,
                   const WindowDesign& design,
                   const FacadePlace& place,
                   const Float& shift)
{
    auto axis = WindowAxis {};
    axis.pitch = layout.bayWidth;
    axis.openFrom = layout.bayWidth * (1.f - opening.width) * 0.5f;
    axis.openSize = layout.bayWidth * opening.width;
    axis.placeSash(shift, design.gap);
    axis.setPanes(design.panesAcross, design.uprightBar);

    auto side = (place.column + design.dividerSide) * 0.5f;
    auto narrowIsFirst = side - floor(side) < 0.25f;
    axis.extraBarAt = select(narrowIsFirst, narrowPart, 1.f - narrowPart);
    axis.extraBar = design.divider;

    auto dividerPlace = axis.origin + axis.openSize * axis.extraBarAt;
    auto isDivided = design.divider > 0.f;
    axis.barredFrom =
        select(isDivided && !narrowIsFirst, dividerPlace, axis.barredFrom);
    axis.barredTo = select(isDivided && narrowIsFirst, dividerPlace, axis.barredTo);

    return axis;
}

WindowAxis storeyAxis(const Float& storeyHeight,
                      const FacadeOpening& opening,
                      const WindowDesign& design,
                      const Float& shift)
{
    auto axis = WindowAxis {};
    axis.pitch = storeyHeight;
    axis.openFrom = storeyHeight * opening.sill;
    axis.openSize = storeyHeight * (opening.head - opening.sill);
    axis.placeSash(shift, design.gap);
    axis.setPanes(design.panesUp, design.levelBar);
    axis.extraBarAt = design.extraBarAt;
    axis.extraBar = design.extraBar;

    return axis;
}
} // namespace

WindowDesign windowDesignOf(const BuildingFields& building,
                            const FacadeOpening& opening)
{
    auto type = building.type();
    auto vintage = building.seed % 5u;
    auto isOldOffice = type == olderOffice;
    auto isDivided = type == apartments && building.seed % 3u != 0u;
    auto isTriple = type == apartments && building.seed % 3u == 0u;

    auto design = WindowDesign {};

    constexpr auto ribbonRelief = 0.1f;
    auto relief = valueOfType(
        type, {0.187f, 0.2f, 0.2f, 0.187f, 0.2f, 0.2f, 0.2f, 0.034f, 0.36f, 0.2f});
    design.relief = select(isRibbon(building), ribbonRelief, relief);
    design.gap = select(type == curtainWall, 0.011f, 0.032f);

    auto across =
        valueOfType(type, {3.f, 1.f, 1.f, 2.f, 1.f, 2.f, 1.f, 1.f, 3.f, 1.f});
    across = select(isDivided, 1.f, across);
    across = select(isOldOffice && vintage < 2u, 3.f - toFloat(vintage), across);
    design.panesAcross =
        select(type == warehouse, 3.f + toFloat(building.seed % 2u), across);

    auto up = valueOfType(type, {4.f, 2.f, 2.f, 3.f, 2.f, 2.f, 1.f, 1.f, 2.f, 1.f});
    up = select(isOldOffice && vintage == 0u, 3.f, up);
    design.panesUp = select(isOldOffice && vintage == 4u, 1.f, up);

    design.uprightBar = valueOfType(type,
                                    {0.026f,
                                     0.026f,
                                     0.026f,
                                     0.026f,
                                     0.022f,
                                     0.026f,
                                     0.038f,
                                     0.015f,
                                     0.026f,
                                     0.026f});
    design.levelBar = valueOfType(type,
                                  {0.033f,
                                   0.033f,
                                   0.033f,
                                   0.033f,
                                   0.03f,
                                   0.033f,
                                   0.048f,
                                   0.023f,
                                   0.033f,
                                   0.033f});

    auto transom = select(isFlushGlass(building.finish()), 0.018f, 0.032f);
    auto extra = select(type == civic, 0.047f, 0.f);
    extra = select(isOldOffice && vintage == 4u, 0.04f, extra);
    extra = select(isTriple, 0.039f, extra);
    design.extraBar = select(type == curtainWall, transom, extra);

    auto at = select(type == civic, 0.766f, 0.733f);
    at = select(isTriple, 0.71f, at);
    auto transomAt = (curtainWallTransom - opening.sill)
                     / max(opening.head - opening.sill, 0.01f);
    design.extraBarAt = select(type == curtainWall, transomAt, at);

    design.divider = select(isDivided, 0.031f, 0.f);
    design.dividerSide = toFloat(building.seed % 2u);

    return design;
}

WindowCoverage windowCoverage(const FacadeLayout& layout,
                              const FacadeOpening& opening,
                              const WindowDesign& design,
                              const FacadePlace& place,
                              const Float2& slope)
{
    auto shift = slope * design.relief;
    auto bay = bayAxis(layout, opening, design, place, shift.x());
    auto storey = storeyAxis(place.storeyHeight, opening, design, shift.y());

    auto storeys = drawnStoreys(layout, place);

    auto lengthsAlong = [&](const Float& along) { return bay.lengthsBefore(along); };
    auto lengthsUp = [&](const Float& up)
    { return storey.lengthsBefore(storeys.fromFoot(up)); };

    auto wide = PartLengths::from(spanAcross(layout, place).average(lengthsAlong));
    auto high = PartLengths::from(spanUpwards(layout, place).average(lengthsUp));

    auto sash = wide.sash * high.sash;

    auto coverage = WindowCoverage {};
    coverage.sill = wide.opening * (high.opening - high.sash);
    coverage.jamb = (wide.opening - wide.sash) * high.sash;
    coverage.glass =
        wide.panes * high.sash - wide.barredPanes * (high.sash - high.panes);
    coverage.frame = sash - coverage.glass;
    coverage.acrossOpening = wide.opening;
    coverage.upOpening = high.opening;

    return coverage;
}
} // namespace blendiny::Render
