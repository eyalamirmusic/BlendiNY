#include "WindowStrips.h"

#include "FacadeFilter.h"
#include "WallShader.h"

#include <array>

namespace blendiny::Render
{
using namespace eacp::GPU;
using EACPModels::Blocks::ComposedProgram;

namespace
{
// The sizes and colours are from districts/empire.js and districts/chrysler.js in
// Blendi's Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.

// Metres.
constexpr auto widestWindow = 1.73f;
constexpr auto barWidth = 0.108f;

constexpr auto mostOfWall = 0.68f;

// Of a window's width or of a storey's height.
struct Stretch
{
    static constexpr Stretch between(float from, float to)
    {
        return {from, to - from};
    }

    float start = 0.f;
    float size = 0.f;
};

struct StripWindow
{
    Stretch glassAcross;
    Stretch lowerSash;
    Stretch upperSash;
    Stretch spandrelBelow;
    Stretch spandrelAbove;
};

constexpr auto empireStateWindow =
    StripWindow {{0.09f, 1.f - 2.f * 0.09f},
                 Stretch::between(0.04f, 0.316f - 0.0135f),
                 Stretch::between(0.316f + 0.0135f, 0.6f),
                 {},
                 Stretch::between(0.65f, 1.f)};

constexpr auto chryslerWindow = StripWindow {Stretch::between(0.07f, 0.93f),
                                             Stretch::between(0.234f, 0.501f),
                                             Stretch::between(0.532f, 0.792f),
                                             Stretch::between(0.f, 0.203f),
                                             Stretch::between(0.828f, 1.f)};

struct StripPaint
{
    Vec3 frame;
    Vec3 bars;
    Vec3 spandrel;
};

constexpr auto casementSteel = Vec3 {0.069f, 0.071f, 0.071f};
constexpr auto paleBars = Vec3 {0.701f, 0.644f, 0.565f};

// By StripStyle. The Chrysler's spandrels include the thin pale ribs over them.
constexpr auto stripPaints =
    std::array {StripPaint {{0.162f, 0.047f, 0.032f},
                            {0.491f, 0.497f, 0.485f},
                            {0.184f, 0.188f, 0.188f}},
                StripPaint {casementSteel, paleBars, {0.494f, 0.443f, 0.368f}},
                StripPaint {casementSteel, paleBars, {0.273f, 0.269f, 0.251f}},
                StripPaint {casementSteel, paleBars, {0.784f, 0.738f, 0.644f}}};

Float lengthBefore(const Stretch& stretch, const Float& distance, const Float& pitch)
{
    return openLengthBefore(
        distance, pitch, pitch * stretch.start, pitch * stretch.size);
}

struct WidthsAcross
{
    explicit WidthsAcross(const Float3& widths)
        : glass(widths.x())
        , window(widths.y())
        , bars(widths.z())
    {
    }

    Float glass;

    // Between two bars.
    Float window;

    Float bars;
};

struct HeightsUp
{
    explicit HeightsUp(const Float2& heights)
        : glass(heights.x())
        , spandrel(heights.y())
    {
    }

    Float glass;
    Float spandrel;
};

// From the wall's first point. `along` is at most the wall's width.
Float3 widthsWithin(ComposedProgram& program,
                    const WindowStrip& strip,
                    const Stretch& glassAcross,
                    const Float& along)
{
    auto& window = strip.windowWidth;
    auto intoStrip = along - strip.start;
    auto intoWindows = clamp(intoStrip, 0.f, strip.width);
    auto withBars = clamp(intoStrip + barWidth * 0.5f, 0.f, strip.width + barWidth);

    auto glass = lengthBefore(glassAcross, intoWindows, window);
    auto betweenBars = openLengthBefore(
        withBars, window, program.constant(barWidth), window - barWidth);

    return float3(glass, betweenBars, withBars - betweenBars);
}

// A pixel sees the walls on both sides too. They are taken to be like this one, so
// that every size of pixel averages to the same.
WidthsAcross averageAcross(ComposedProgram& program,
                           const WindowStrip& strip,
                           const Stretch& glassAcross,
                           const FacadeLayout& layout,
                           const FacadePlace& place)
{
    constexpr auto wallsInRow = 3.f;

    auto lengthsBefore = [&](const Float& along)
    {
        auto walls = floor(along / layout.width);
        auto intoWall = along - walls * layout.width;

        return widthsWithin(program, strip, glassAcross, layout.width) * walls
               + widthsWithin(program, strip, glassAcross, intoWall);
    };

    // Strips a few pixels apart would beat with the pixels, so they blur early.
    constexpr auto mostBlur = 0.8f;
    auto blur = mostBlur * smoothstep(0.1f, 0.35f, place.pixelWidth / layout.width);

    auto span = FilterSpan {place.along + layout.width,
                            place.pixelWidth * (1.f + blur),
                            layout.width,
                            layout.width * wallsInRow};

    return WidthsAcross {span.average(lengthsBefore)};
}

HeightsUp averageUp(const StripWindow& window,
                    const FacadeLayout& layout,
                    const FacadePlace& place)
{
    auto& storey = layout.upperStorey;

    auto lengthsBefore = [&](const Float& up)
    {
        auto glass = lengthBefore(window.lowerSash, up, storey)
                     + lengthBefore(window.upperSash, up, storey);
        auto spandrel = lengthBefore(window.spandrelAbove, up, storey);

        if (window.spandrelBelow.size > 0.f)
            spandrel = spandrel + lengthBefore(window.spandrelBelow, up, storey);

        return float2(glass, spandrel);
    };

    auto span = FilterSpan {place.up - layout.groundStorey,
                            place.pixelHeight,
                            storey,
                            layout.storeysTop - layout.groundStorey};

    return HeightsUp {span.average(lengthsBefore)};
}
} // namespace

WindowStrip windowStripOf(const WallFields& wall,
                          const BuildingFields& building,
                          const FacadeLayout& layout)
{
    auto windows = toFloat(wall.elevation & 0xffu);

    auto strip = WindowStrip {};
    strip.isDrawn = windows > 0.f && !isBlankWall(wall);
    strip.width = min(windows * widestWindow, layout.width * mostOfWall);
    strip.windowWidth = strip.width / max(windows, 1.f);
    strip.start = (layout.width - strip.width) * 0.5f;
    strip.style = building.strips();

    return strip;
}

StripColours stripColoursOf(ComposedProgram& program, const WindowStrip& strip)
{
    auto colourOf = [&](Vec3 StripPaint::* part)
    {
        auto channel = [&](float Vec3::* member)
        {
            auto value = program.constant(stripPaints.front().*part.*member);

            for (auto style = std::size_t {1}; style < stripPaints.size(); ++style)
                value = select(strip.style == (unsigned) style,
                               stripPaints[style].*part.*member,
                               value);

            return value;
        };

        return float3(channel(&Vec3::x), channel(&Vec3::y), channel(&Vec3::z));
    };

    return {colourOf(&StripPaint::frame),
            colourOf(&StripPaint::bars),
            colourOf(&StripPaint::spandrel)};
}

FacadeLayout WindowStrip::paneLayout(const FacadeLayout& layout) const
{
    auto panes = layout;
    panes.bayWidth = select(isDrawn, windowWidth, layout.bayWidth);
    return panes;
}

FacadePlace WindowStrip::panePlace(const FacadePlace& place) const
{
    // Keeps the windows of a strip from repeating those of the next wall.
    constexpr auto columnsApart = 29.f;

    auto window = floor((place.along - start) / max(windowWidth, 0.01f));

    auto pane = place;
    pane.column = select(
        isDrawn && !place.isGroundStorey, window * columnsApart, place.column);
    return pane;
}

StripCoverage stripCoverage(ComposedProgram& program,
                            const WindowStrip& strip,
                            const FacadeLayout& layout,
                            const GroundShares& ground,
                            const FacadePlace& place)
{
    auto none = program.constant(0.f);
    auto parts = program.var(float4(none, none, none, none));

    auto drawWhen = [&](const Bool& condition, const StripWindow& window)
    {
        program.ifThen(condition,
                       [&]
                       {
                           auto wide = averageAcross(
                               program, strip, window.glassAcross, layout, place);
                           auto high = averageUp(window, layout, place);
                           auto glass = wide.glass * high.glass;
                           auto spandrel = wide.window * high.spandrel;
                           auto frame = wide.window - glass - spandrel;

                           parts = float4(glass, frame, wide.bars, spandrel);
                       });
    };

    auto isEmpireState = strip.style == (unsigned) StripStyle::redFrames;
    drawWhen(strip.isDrawn && isEmpireState, empireStateWindow);
    drawWhen(strip.isDrawn && !isEmpireState, chryslerWindow);

    auto whole = select(strip.isDrawn, 1.f - ground.drawnStorey, 0.f);
    auto shares = parts.get() * whole;

    return {whole, shares.x(), shares.y(), shares.z(), shares.w()};
}

void replaceWithStrip(const StripCoverage& strip,
                      WindowCoverage& windows,
                      TrimCoverage& trim,
                      CorniceCoverage& cornice)
{
    auto kept = 1.f - strip.whole;

    windows.sill = windows.sill * kept;
    windows.jamb = windows.jamb * kept;
    windows.frame = windows.frame * kept;
    windows.glass = windows.glass * kept + strip.glass;

    trim.trim = trim.trim * kept;
    trim.metal = trim.metal * kept;
    trim.backing = trim.backing * kept + strip.stone();

    cornice.whole = cornice.whole * kept;
    cornice.trim = cornice.trim * kept;
    cornice.shade = cornice.shade * kept;
}
} // namespace blendiny::Render
