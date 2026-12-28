#include "SignLetters.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace blendiny::Landmarks
{
// The letters of RADIOCITY are from districts/rockefeller.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace SignLetters
{
namespace
{
// Of a letter's drawing, with y downwards.
struct Pen
{
    float x = 0.f;
    float y = 0.f;
};

constexpr auto drawnMiddle = Pen {46.f, 57.f};
constexpr auto drawnPitch = 113.f;
constexpr auto drawnHeight = 92.f;
constexpr auto spaceShare = 0.536f;

// The middle of a stroke. One that ends where it starts is a loop.
struct PenLine
{
    PenLine& to(Pen point)
    {
        points.add(point);
        return *this;
    }

    // Along a cubic Bezier curve.
    PenLine& curve(Pen first, Pen second, Pen end)
    {
        constexpr auto steps = 5;
        auto start = points.back();

        for (auto step = 1; step < steps; ++step)
        {
            auto t = (float) step / (float) steps;
            auto s = 1.f - t;
            auto weights =
                std::array {s * s * s, 3.f * s * s * t, 3.f * s * t * t, t * t * t};

            auto mix = [&](float a, float b, float c, float d)
            {
                return a * weights[0] + b * weights[1] + c * weights[2]
                       + d * weights[3];
            };

            points.add({mix(start.x, first.x, second.x, end.x),
                        mix(start.y, first.y, second.y, end.y)});
        }

        return to(end);
    }

    eacp::Vector<Pen> points;
};

PenLine from(Pen start)
{
    return PenLine {{start}};
}

eacp::Vector<PenLine> linesOf(char letter)
{
    switch (letter)
    {
        case 'A':
            return {from({4, 103}).to({46, 11}).to({88, 103}),
                    from({20, 72}).to({72, 72})};
        case 'C':
            return {from({81, 23})
                        .curve({64, 1}, {9, 1}, {9, 55})
                        .curve({9, 106}, {62, 112}, {82, 88})};
        case 'D':
            return {from({12, 57})
                        .to({12, 11})
                        .to({39, 11})
                        .curve({102, 11}, {102, 103}, {39, 103})
                        .to({12, 103})
                        .to({12, 57})};
        case 'H':
            return {from({12, 11}).to({12, 103}),
                    from({80, 11}).to({80, 103}),
                    from({12, 57}).to({80, 57})};
        case 'I':
            return {from({46, 11}).to({46, 103})};
        case 'L':
            return {from({16, 11}).to({16, 103}).to({80, 103})};
        case 'M':
            return {
                from({7, 103}).to({7, 11}).to({46, 72}).to({85, 11}).to({85, 103})};
        case 'O':
            return {from({46, 11})
                        .curve({98, 11}, {98, 103}, {46, 103})
                        .curve({-6, 103}, {-6, 11}, {46, 11})};
        case 'R':
            return {from({11, 103})
                        .to({11, 11})
                        .to({49, 11})
                        .curve({94, 11}, {94, 64}, {49, 64})
                        .to({11, 64}),
                    from({47, 64}).to({82, 103})};
        case 'S':
            return {from({79, 25})
                        .curve({68, 4}, {14, 4}, {14, 33})
                        .curve({14, 62}, {80, 48}, {80, 80})
                        .curve({80, 110}, {22, 110}, {11, 87})};
        case 'T':
            return {from({4, 11}).to({88, 11}), from({46, 11}).to({46, 103})};
        case 'U':
            return {from({12, 11})
                        .to({12, 66})
                        .curve({12, 115}, {80, 115}, {80, 66})
                        .to({80, 11})};
        case 'Y':
            return {from({4, 11}).to({46, 59}).to({88, 11}),
                    from({46, 59}).to({46, 103})};
        default:
            return {};
    }
}

struct Direction
{
    float across = 0.f;
    float up = 0.f;
};

Direction unitFrom(const Slab::Corner& start, const Slab::Corner& end)
{
    auto across = end.across - start.across;
    auto up = end.height - start.height;
    auto length = std::hypot(across, up);
    return {across / length, up / length};
}

// From the middle of a stroke to its left edge, in half strokes, where two of its
// pieces meet.
Direction mitreBetween(Direction before, Direction after)
{
    constexpr auto longest = 1.5f;

    auto across = -(before.up + after.up);
    auto up = before.across + after.across;
    auto length = std::hypot(across, up);
    auto reach = std::min(2.f / length, longest);
    return {across / length * reach, up / length * reach};
}

void addStroke(eacp::Vector<Solid>& solids,
               const eacp::Vector<Slab::Corner>& points,
               const SignText& line)
{
    auto numPieces = points.size() - 1;
    auto& start = points[0];
    auto& end = points[numPieces];
    auto isLoop = start.across == end.across && start.height == end.height;

    auto directionOf = [&](int piece)
    { return unitFrom(points[piece], points[piece + 1]); };

    auto edgeAt = [&](int point, float side) -> Slab::Corner
    {
        auto before = point > 0 ? point - 1 : isLoop ? numPieces - 1 : 0;
        auto after = point < numPieces ? point : isLoop ? 0 : numPieces - 1;
        auto mitre = mitreBetween(directionOf(before), directionOf(after));
        auto reach = side * line.stroke * 0.5f;

        return {points[point].across + mitre.across * reach,
                points[point].height + mitre.up * reach};
    };

    for (auto piece = 0; piece < numPieces; ++piece)
        solids.add({.shape = Slab {.outline = {edgeAt(piece, -1.f),
                                               edgeAt(piece + 1, -1.f),
                                               edgeAt(piece + 1, 1.f),
                                               edgeAt(piece, 1.f)},
                                   .back = line.middle.z,
                                   .front = line.middle.z + line.depth},
                    .colour = line.colour});
}

float widthOf(char letter, float pitch)
{
    return letter == ' ' ? pitch * spaceShare : pitch;
}
} // namespace
} // namespace SignLetters

void addSignText(eacp::Vector<Solid>& solids, const SignText& line)
{
    auto width = 0.f;

    for (auto letter: line.text)
        width += SignLetters::widthOf(letter, line.pitch);

    auto acrossUnit = line.pitch / SignLetters::drawnPitch;
    auto upUnit = (line.height - line.stroke) / SignLetters::drawnHeight;
    auto left = line.middle.x - width * 0.5f;

    for (auto letter: line.text)
    {
        auto letterWidth = SignLetters::widthOf(letter, line.pitch);
        auto middle = left + letterWidth * 0.5f;
        left += letterWidth;

        for (auto& drawn: SignLetters::linesOf(letter))
        {
            auto points = eacp::Vector<Slab::Corner> {};

            for (auto [x, y]: drawn.points)
                points.add(
                    {middle + (x - SignLetters::drawnMiddle.x) * acrossUnit,
                     line.middle.y + (SignLetters::drawnMiddle.y - y) * upUnit});

            SignLetters::addStroke(solids, points, line);
        }
    }
}
} // namespace blendiny::Landmarks
