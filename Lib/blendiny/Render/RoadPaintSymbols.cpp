// The bicycle, arrow and chevrons are ported from Manhattan's city/markings.js,
// Copyright (c) 2026 Blendi, under the MIT License. See THIRD_PARTY.md.

#include "RoadPaintSymbols.h"

#include <eacp/Core/Maths/Vec.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <numbers>
#include <span>
#include <string_view>

namespace blendiny::Render
{
namespace
{
using eacp::Maths::Vec2;

class SymbolCanvas
{
public:
    explicit SymbolCanvas(std::span<std::uint8_t> pixelsToFill)
        : pixels(pixelsToFill)
    {
    }

    void addLine(std::span<const Vec2> points, float width)
    {
        for (auto index = std::size_t {1}; index < points.size(); ++index)
            addSegment(points[index - 1], points[index], width);
    }

    void addLine(std::initializer_list<Vec2> points, float width)
    {
        addLine(std::span {points.begin(), points.size()}, width);
    }

    void addEllipse(Vec2 centre, Vec2 radii, float width)
    {
        constexpr auto numSides = 32;
        constexpr auto fullTurn = 2.f * std::numbers::pi_v<float>;

        auto pointAt = [&](int side)
        {
            auto angle = fullTurn * (float) side / numSides;
            return Vec2 {centre.x + radii.x * std::cos(angle),
                         centre.y + radii.y * std::sin(angle)};
        };

        for (auto side = 0; side < numSides; ++side)
            addSegment(pointAt(side), pointAt(side + 1), width);
    }

private:
    void addSegment(Vec2 from, Vec2 to, float width)
    {
        auto reach = width / 2.f + 1.f;

        auto pixelAt = [](float position)
        { return std::clamp((int) position, 0, roadPaintSymbolPixels - 1); };

        auto lastRow = pixelAt(std::max(from.y, to.y) + reach);
        auto lastColumn = pixelAt(std::max(from.x, to.x) + reach);

        for (auto row = pixelAt(std::min(from.y, to.y) - reach); row <= lastRow;
             ++row)
            for (auto column = pixelAt(std::min(from.x, to.x) - reach);
                 column <= lastColumn;
                 ++column)
            {
                auto middle = Vec2 {(float) column + 0.5f, (float) row + 0.5f};
                auto inside = width / 2.f - distanceToSegment(middle, from, to);
                auto coverage = std::clamp(inside + 0.5f, 0.f, 1.f);
                auto& pixel =
                    pixels[(std::size_t) (row * roadPaintSymbolPixels + column)];
                pixel =
                    std::max(pixel, (std::uint8_t) std::lround(coverage * 255.f));
            }
    }

    static float distanceToSegment(Vec2 point, Vec2 from, Vec2 to)
    {
        auto alongX = to.x - from.x;
        auto alongY = to.y - from.y;
        auto squaredLength = alongX * alongX + alongY * alongY;
        auto projected = (point.x - from.x) * alongX + (point.y - from.y) * alongY;
        auto share = std::clamp(projected / squaredLength, 0.f, 1.f);

        return std::hypot(point.x - from.x - share * alongX,
                          point.y - from.y - share * alongY);
    }

    std::span<std::uint8_t> pixels;
};

void drawBike(SymbolCanvas& canvas)
{
    constexpr auto width = 13.f;

    for (auto wheel: {60.f, 196.f})
        canvas.addEllipse({wheel, 185.f}, {37.f, 42.f}, width);

    canvas.addLine({{60.f, 185.f},
                    {98.f, 136.f},
                    {165.f, 136.f},
                    {121.f, 185.f},
                    {60.f, 185.f}},
                   width);
    canvas.addLine({{121.f, 185.f}, {88.f, 110.f}}, width);
    canvas.addLine({{68.f, 109.f}, {107.f, 109.f}}, width);
    canvas.addLine({{196.f, 185.f}, {153.f, 103.f}, {179.f, 103.f}, {188.f, 114.f}},
                   width);
}

void drawArrow(SymbolCanvas& canvas)
{
    constexpr auto width = 20.f;

    canvas.addLine({{128.f, 22.f}, {128.f, 80.f}}, width);
    canvas.addLine({{80.f, 52.f}, {128.f, 18.f}, {176.f, 52.f}}, width);
}

void drawChevrons(SymbolCanvas& canvas)
{
    constexpr auto width = 18.f;

    for (auto lower: {0.f, 32.f})
        canvas.addLine(
            {{38.f, 52.f + lower}, {128.f, 24.f + lower}, {218.f, 52.f + lower}},
            width);
}

// Strokes in a unit square, y down.
eacp::Vector<eacp::Vector<Vec2>> strokesOf(char letter)
{
    switch (letter)
    {
        case 'B':
            return {{{0.f, 0.5f},
                     {0.f, 0.f},
                     {0.7f, 0.f},
                     {1.f, 0.12f},
                     {1.f, 0.38f},
                     {0.7f, 0.5f},
                     {0.f, 0.5f},
                     {0.f, 1.f},
                     {0.7f, 1.f},
                     {1.f, 0.88f},
                     {1.f, 0.62f},
                     {0.7f, 0.5f}}};
        case 'U':
            return {{{0.f, 0.f},
                     {0.f, 0.85f},
                     {0.3f, 1.f},
                     {0.7f, 1.f},
                     {1.f, 0.85f},
                     {1.f, 0.f}}};
        case 'S':
            return {{{1.f, 0.2f},
                     {0.7f, 0.f},
                     {0.3f, 0.f},
                     {0.f, 0.15f},
                     {0.f, 0.35f},
                     {0.3f, 0.5f},
                     {0.7f, 0.5f},
                     {1.f, 0.65f},
                     {1.f, 0.85f},
                     {0.7f, 1.f},
                     {0.3f, 1.f},
                     {0.f, 0.8f}}};
        case 'O':
            return {{{0.3f, 0.f},
                     {0.7f, 0.f},
                     {1.f, 0.15f},
                     {1.f, 0.85f},
                     {0.7f, 1.f},
                     {0.3f, 1.f},
                     {0.f, 0.85f},
                     {0.f, 0.15f},
                     {0.3f, 0.f}}};
        case 'N':
            return {{{0.f, 1.f}, {0.f, 0.f}, {1.f, 1.f}, {1.f, 0.f}}};
        case 'L':
            return {{{0.f, 0.f}, {0.f, 1.f}, {1.f, 1.f}}};
        case 'Y':
            return {{{0.f, 0.f}, {0.5f, 0.5f}, {1.f, 0.f}},
                    {{0.5f, 0.5f}, {0.5f, 1.f}}};
        default:
            return {};
    }
}

void drawWord(SymbolCanvas& canvas, std::string_view word, float top)
{
    constexpr auto strokeWidth = 17.f;
    constexpr auto letterPitch = 62.f;
    constexpr auto letterWidth = 33.f;
    constexpr auto letterHeight = 80.f;

    auto wordWidth = letterPitch * (float) (word.size() - 1) + letterWidth;
    auto left = (roadPaintSymbolPixels - wordWidth) / 2.f;

    for (auto letter: word)
    {
        for (auto& stroke: strokesOf(letter))
        {
            for (auto& point: stroke)
                point = {left + point.x * letterWidth, top + point.y * letterHeight};

            canvas.addLine(std::span {stroke.data(), stroke.getSize()}, strokeWidth);
        }

        left += letterPitch;
    }
}

// The driver reaches the lower word first.
void drawBusOnly(SymbolCanvas& canvas)
{
    drawWord(canvas, "ONLY", 24.f);
    drawWord(canvas, "BUS", 146.f);
}
} // namespace

eacp::Vector<std::uint8_t> roadPaintSymbolImages()
{
    constexpr auto pixelsPerSymbol = roadPaintSymbolPixels * roadPaintSymbolPixels;

    auto images = eacp::Vector<std::uint8_t>(pixelsPerSymbol * numRoadPaintSymbols);

    auto imageOf = [&](RoadPaintSymbol symbol)
    {
        return std::span {images.data(), images.getSize()}.subspan(
            (std::size_t) symbol * pixelsPerSymbol, pixelsPerSymbol);
    };

    std::ranges::fill(imageOf(RoadPaintSymbol::None), (std::uint8_t) 255);

    auto lane = SymbolCanvas {imageOf(RoadPaintSymbol::BikeAndArrow)};
    drawBike(lane);
    drawArrow(lane);

    auto sharedLane = SymbolCanvas {imageOf(RoadPaintSymbol::BikeAndChevrons)};
    drawBike(sharedLane);
    drawChevrons(sharedLane);

    auto busLane = SymbolCanvas {imageOf(RoadPaintSymbol::BusOnly)};
    drawBusOnly(busLane);

    return images;
}
} // namespace blendiny::Render
