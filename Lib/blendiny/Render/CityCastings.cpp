// Ported from foundry() in city/pavement.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
#include "CityCastings.h"

#include "PlateCanvas.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string_view>

namespace blendiny::Render
{
namespace
{
constexpr auto bytesPerCastingTexel = 4;
constexpr auto treadRadius = 101.0;

// Heights are bytes: 0 is the deepest.
class CastingCanvas
{
public:
    CastingCanvas()
    {
        constexpr auto ground = 19;
        constexpr auto half = cityCastingSize / 2.0;
        box(-half, -half, cityCastingSize, cityCastingSize, ground);
    }

    void disc(double x, double y, double radius, int height)
    {
        canvas.addDisc({x, y}, radius);
        fill(height);
    }

    void box(double left, double top, double width, double length, int height)
    {
        canvas.addBox({left, top}, width, length);
        fill(height);
    }

    void line(const PlatePoint& from, const PlatePoint& to, double width, int height)
    {
        canvas.addLine(from, to, width);
        fill(height);
    }

    void stud(double x, double y)
    {
        disc(x, y, 5.0, 229);
        disc(x, y, 4.0, 47);
        disc(x, y, 2.0, 191);
    }

    // Raised letters and the groove beside them.
    void word(std::string_view letters, const PlatePoint& middle, double typeSize)
    {
        canvas.addWord(letters, {middle.x + 1.0, middle.y + 2.0}, typeSize);
        fill(9);
        canvas.addWord(letters, middle, typeSize);
        fill(207);
    }

    struct Ring
    {
        double radius = 0.0;
        int height = 0;
    };

    // From the outermost, each over the one before.
    void rings(std::initializer_list<Ring> all)
    {
        for (auto& ring: all)
            disc(0.0, 0.0, ring.radius, ring.height);
    }

    PlateCanvas canvas {cityCastingSize};

private:
    void fill(int height) { canvas.paint(height << 16 | height << 8 | height); }
};

void addPairedBars(CastingCanvas& casting, int column, int row)
{
    auto middleX = column * 17.6;
    auto middleY = (row > 0 ? 1.0 : -1.0) * (std::abs(row) * 17.94 + 2.43);
    auto isTurned = (column + row) % 2 != 0;

    auto bar = [&](double left, double top, double width, double length, int height)
    {
        if (isTurned)
            casting.box(
                middleX - top - length, middleY + left, length, width, height);
        else
            casting.box(middleX + left, middleY + top, width, length, height);
    };

    for (auto left: {-6.0, 1.47})
    {
        bar(left - 1.21, -7.91, 6.84, 15.82, 44);
        bar(left, -6.59, 4.46, 13.18, 181);
        bar(left + 0.61, -6.58, 1.02, 12.71, 212);
        bar(left + 0.21, -6.47, 4.13, 1.06, 219);
    }
}

void drawSewer(CastingCanvas& casting)
{
    casting.rings({{120.0, 43},
                   {118.0, 150},
                   {114.0, 178},
                   {111.0, 26},
                   {109.0, 15},
                   {106.0, 172},
                   {103.0, 103}});

    casting.canvas.clipToDisc(treadRadius);

    for (auto row = -6; row <= 6; ++row)
        for (auto column = -6; column <= 6; ++column)
        {
            constexpr auto rowOfSmallPrint = 3;
            auto isUnderLetters =
                row == 0 || (row == rowOfSmallPrint && std::abs(column) <= 4);

            if (!isUnderLetters && column * column + row * row <= 35)
                addPairedBars(casting, column, row);
        }

    casting.canvas.stopClipping();

    casting.box(-102.0, -11.53, 204.0, 23.06, 103);
    casting.word("N.Y.C.  S E W E R", {0.0, 0.48}, 20.72);
    casting.box(-77.0, 47.8, 154.0, 17.49, 103);
    casting.word("MADE IN INDIA", {0.0, 56.1}, 14.87);

    for (auto side: {-1.0, 1.0})
    {
        casting.disc(side * 107.0, 0.0, 11.0, 24);
        casting.disc(side * 104.0, 0.0, 8.8, 17);
        casting.disc(side * 105.0, 0.0, 5.3, 2);

        for (auto y: {-8.0, 8.0})
            casting.disc(side * 104.0, y, 1.99, 183);
    }
}

void drawElectric(CastingCanvas& casting)
{
    casting.rings({{120.0, 49},
                   {118.0, 131},
                   {116.0, 68},
                   {113.0, 12},
                   {110.0, 176},
                   {106.0, 155}});

    casting.canvas.clipToDisc(treadRadius);

    for (auto row = -15; row <= 15; ++row)
        for (auto column = -2; column < 2; ++column)
        {
            constexpr auto slotLength = 44.0;
            constexpr auto half = slotLength / 2.0;
            auto x = column * 51.4 + 3.5;
            auto y = row * 6.49;
            auto toMiddle = std::max(0.0, std::abs(x + half) - half);

            if (std::sqrt(toMiddle * toMiddle + y * y) > 99.0)
                continue;

            casting.box(x - 1.0, y - 2.34, slotLength + 2.0, 5.02, 192);
            casting.box(x, y - 1.92, slotLength, 3.58, 7);
            casting.box(x, y - 1.98, slotLength, 0.74, 42);
        }

    casting.canvas.stopClipping();

    for (auto side: {-1.0, 1.0})
    {
        for (auto x: {-59.0, 59.0})
        {
            casting.box(x - 4.0, side * 83.0 - 5.0, 8.0, 10.0, 64);
            casting.box(x - 2.0, side * 83.0 - 4.0, 4.0, 8.0, 12);
        }

        casting.disc(side * 81.0, 0.0, 11.0, 151);
        casting.disc(side * 81.0, 0.0, 7.0, 21);
        casting.disc(side * 81.0, 0.0, 5.0, 89);
        casting.box(side * 81.0 - 2.0, -2.0, 4.0, 4.0, 9);
    }

    casting.rings({{21.0, 162}, {18.0, 85}, {15.0, 117}});
    casting.word("NYC", {0.0, -4.0}, 8.0);
    casting.word("ELEC", {0.0, 5.0}, 9.0);
}

void drawHatchTread(CastingCanvas& casting)
{
    for (auto y = -95; y < 103; y += 9)
        for (auto x = -97; x < 103; x += 11)
        {
            auto lean = y % 2 == 0 ? 2.2 : -2.2;
            auto rise = x % 2 == 0 ? lean : -lean;
            casting.line({x - 2.7, y - rise}, {x + 2.7, y + rise}, 3.0, 168);
        }
}

void drawHatchHinge(CastingCanvas& casting, double side, double end)
{
    casting.box(side * 101.0 - 12.0, end * 69.0 - 8.0, 24.0, 16.0, 53);
    casting.box(side * 101.0 - 11.0, end * 69.0 - 6.0, 22.0, 12.0, 170);
    casting.box(side * 105.0 - 3.0, end * 69.0 - 8.0, 6.0, 16.0, 212);
    casting.stud(side * 95.0, end * 69.0);
    casting.stud(side * 114.0, end * 114.0);
}

void drawHatch(CastingCanvas& casting)
{
    struct Frame
    {
        double half = 0.0;
        int height = 0;
    };

    for (auto& [half, height]: {Frame {119.0, 162},
                                Frame {113.0, 31},
                                Frame {111.0, 127},
                                Frame {107.0, 8},
                                Frame {103.0, 82}})
        casting.box(-half, -half, half * 2.0, half * 2.0, height);

    drawHatchTread(casting);
    casting.box(-2.0, -106.0, 4.0, 212.0, 5);

    for (auto side: {-1.0, 1.0})
    {
        for (auto end: {-1.0, 1.0})
            drawHatchHinge(casting, side, end);

        casting.box(side * 15.0 - 8.0, 3.0, 16.0, 38.0, 38);
        casting.box(side * 15.0 - 6.0, 5.0, 12.0, 34.0, 151);
        casting.box(side * 15.0 - 4.0, 8.0, 8.0, 28.0, 9);
        casting.box(side * 15.0 - 3.0, 9.0, 6.0, 26.0, 73);
    }

    casting.box(-72.0, -67.0, 49.0, 22.0, 63);
    casting.word("NYC", {-47.0, -55.0}, 15.0);
}

void drawWater(CastingCanvas& casting)
{
    casting.rings({{119.0, 97},
                   {116.0, 149},
                   {109.0, 188},
                   {107.0, 31},
                   {105.0, 129},
                   {103.0, 5},
                   {99.0, 170},
                   {94.0, 131},
                   {91.0, 36},
                   {89.0, 73},
                   {85.0, 153},
                   {79.0, 93}});

    for (auto side: {-1.0, 1.0})
    {
        casting.box(-19.0, side * 85.0 - 7.0, 38.0, 14.0, 21);
        casting.box(-15.0, side * 85.0 - 4.0, 30.0, 8.0, 3);
        casting.stud(side * 82.0, 0.0);
    }

    casting.word("N Y C", {0.0, -21.0}, 33.0);
    casting.word("WATER", {0.0, 19.0}, 28.0);
}

CastingCanvas drawn(CityCasting kind)
{
    auto casting = CastingCanvas {};

    switch (kind)
    {
        case CityCasting::Sewer:
            drawSewer(casting);
            break;
        case CityCasting::Electric:
            drawElectric(casting);
            break;
        case CityCasting::Hatch:
            drawHatch(casting);
            break;
        case CityCasting::Water:
            drawWater(casting);
            break;
    }

    return casting;
}

struct ChalkLine
{
    double width = 0.0;

    // Texels from the corner with the lowest x and y.
    eacp::Vector<PlatePoint> points;
};

// Four drawings, which have nothing to do with the castings that share their place.
eacp::Vector<ChalkLine> chalkLinesOf(int drawing)
{
    switch (drawing)
    {
        case 0:
            return {{3.9, {{37, 79}, {36, 104}, {39, 138}, {38, 153}}},
                    {4.4, {{49, 146}, {50, 117}, {47, 93}}},
                    {3.7, {{18, 141}, {39, 163}, {62, 144}}},
                    {4.1, {{30, 53}, {57, 53}}},
                    {4.5, {{201, 131}, {200, 182}}}};
        case 1:
            return {{4.4, {{43, 56}, {59, 43}, {93, 37}, {154, 36}, {212, 40}}},
                    {3.4, {{91, 20}, {88, 52}}},
                    {3.5, {{123, 25}, {122, 43}}},
                    {3.6, {{149, 24}, {150, 47}}},
                    {3.4, {{207, 57}, {203, 26}}}};
        case 2:
            return {
                {4.6, {{189, 68}, {202, 99}, {202, 139}, {192, 172}, {181, 185}}},
                {4.1, {{160, 192}, {129, 198}, {96, 195}, {74, 187}}},
                {5.1, {{122, 205}, {126, 241}}},
                {3.9, {{139, 211}, {102, 234}}}};
        default:
            return {{4.7, {{31, 159}, {55, 138}, {66, 108}, {58, 75}, {46, 56}}},
                    {3.8, {{38, 98}, {70, 93}}},
                    {3.7, {{52, 168}, {80, 147}}},
                    {4.2, {{157, 207}, {204, 204}, {215, 212}}}};
    }
}

PlateCanvas chalkDrawing(int drawing)
{
    struct Pass
    {
        double width = 0.0;
        int strength = 0;
    };

    constexpr auto half = cityCastingSize / 2.0;
    auto canvas = PlateCanvas {cityCastingSize};

    for (auto& line: chalkLinesOf(drawing))
        for (auto& [width, strength]:
             {Pass {2.6, 17}, Pass {1.41, 42}, Pass {1.0, 177}})
        {
            for (auto index = 1; index < line.points.size(); ++index)
            {
                auto& from = line.points[index - 1];
                auto& to = line.points[index];
                canvas.addLine({from.x - half, from.y - half},
                               {to.x - half, to.y - half},
                               line.width * width);
            }

            canvas.brighten(strength);
        }

    return canvas;
}
} // namespace

eacp::Vector<std::uint8_t> cityCastingBytes()
{
    auto bytes = eacp::Vector<std::uint8_t>(
        cityCastingAtlasSize * cityCastingAtlasSize * bytesPerCastingTexel);

    for (auto kind = 0; kind < numCityCastings; ++kind)
    {
        auto casting = drawn((CityCasting) kind);
        auto chalk = chalkDrawing(kind);
        auto left = kind % 2 * cityCastingSize;
        auto top = kind / 2 * cityCastingSize;

        for (auto row = 0; row < cityCastingSize; ++row)
            for (auto column = 0; column < cityCastingSize; ++column)
            {
                auto texel = (top + row) * cityCastingAtlasSize + left + column;
                auto* target = &bytes[texel * bytesPerCastingTexel];
                target[0] = casting.canvas.colourAt(column, row)[0];
                target[2] = chalk.colourAt(column, row)[2];
                target[3] = (std::uint8_t) PlateCanvas::opaque;
            }
    }

    return bytes;
}

eacp::GPU::MipChain cityCastingLevels()
{
    auto bytes = cityCastingBytes();
    return eacp::GPU::buildMipChain(bytes.data(),
                                    cityCastingAtlasSize,
                                    cityCastingAtlasSize,
                                    eacp::GPU::TextureFormat::RGBA8Unorm);
}
} // namespace blendiny::Render
