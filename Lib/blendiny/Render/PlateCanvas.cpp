#include "PlateCanvas.h"

#include "StrokeLetters.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Render
{
namespace
{
// Of the original's Arial Bold, as shares of the type size.
constexpr auto heightOfCapitals = 0.716;
constexpr auto widthOfStrokes = 0.146;
constexpr auto spaceBesideLetter = 0.065;

double lengthOf(const PlatePoint& point)
{
    return std::sqrt(point.x * point.x + point.y * point.y);
}

int shareOf(int value, int share)
{
    return (value * share + PlateCanvas::opaque / 2) / PlateCanvas::opaque;
}

double advanceOf(char letter)
{
    switch (letter)
    {
        case ' ':
        case '.':
        case 'I':
            return 0.278;
        case 'L':
        case 'T':
        case 'o':
            return 0.611;
        case 'E':
        case 'S':
        case 'Y':
            return 0.667;
        case 'M':
            return 0.833;
        case 'W':
            return 0.944;
        default:
            return 0.722;
    }
}
} // namespace

PlateCanvas::PlateCanvas(int texelsPerSide)
    : size(texelsPerSide)
    , coverage(texelsPerSide * texelsPerSide)
    , colours(texelsPerSide * texelsPerSide)
    , shape(emptyBox())
{
}

void PlateCanvas::addDisc(const PlatePoint& middle, double radius)
{
    addWhere(
        middle,
        middle,
        radius,
        [&](const PlatePoint& point)
        { return radius - lengthOf({point.x - middle.x, point.y - middle.y}); });
}

void PlateCanvas::addRing(const PlatePoint& middle, double radius, double width)
{
    addOpenRing(middle, radius, width, 0.0);
}

void PlateCanvas::addOpenRing(const PlatePoint& middle,
                              double radius,
                              double width,
                              double halfGap)
{
    auto end = PlatePoint {radius * std::sin(halfGap), radius * std::cos(halfGap)};

    auto insideAt = [&](const PlatePoint& point)
    {
        auto across = std::abs(point.x - middle.x);
        auto up = middle.y - point.y;
        auto isInGap = halfGap > 0.0 && up > 0.0 && across * end.y < up * end.x;
        auto distance = isInGap ? lengthOf({across - end.x, up - end.y})
                                : std::abs(lengthOf({across, up}) - radius);
        return width / 2.0 - distance;
    };

    addWhere(middle, middle, radius + width / 2.0, insideAt);
}

void PlateCanvas::addLine(const PlatePoint& from, const PlatePoint& to, double width)
{
    auto along = PlatePoint {to.x - from.x, to.y - from.y};
    auto squaredLength = along.x * along.x + along.y * along.y;

    auto insideAt = [&](const PlatePoint& point)
    {
        auto fromStart = PlatePoint {point.x - from.x, point.y - from.y};
        auto share = 0.0;

        if (squaredLength > 0.0)
            share = std::clamp((fromStart.x * along.x + fromStart.y * along.y)
                                   / squaredLength,
                               0.0,
                               1.0);

        return width / 2.0
               - lengthOf(
                   {fromStart.x - share * along.x, fromStart.y - share * along.y});
    };

    addWhere({std::min(from.x, to.x), std::min(from.y, to.y)},
             {std::max(from.x, to.x), std::max(from.y, to.y)},
             width / 2.0,
             insideAt);
}

void PlateCanvas::addBox(const PlatePoint& topLeft, double width, double height)
{
    auto overlap = [](double start, double length, double texel)
    {
        return std::max(std::min(start + length, texel + 0.5)
                            - std::max(start, texel - 0.5),
                        0.0);
    };

    auto insideAt = [&](const PlatePoint& point)
    {
        constexpr auto edge = 0.5;
        return overlap(topLeft.x, width, point.x)
                   * overlap(topLeft.y, height, point.y)
               - edge;
    };

    addWhere(topLeft, {topLeft.x + width, topLeft.y + height}, 0.0, insideAt);
}

void PlateCanvas::addLetter(char letter,
                            const PlatePoint& middle,
                            double typeSize,
                            double turn)
{
    auto stroke = typeSize * widthOfStrokes;
    auto height = typeSize * heightOfCapitals - stroke;
    auto width = typeSize * (advanceOf(letter) - 2.0 * spaceBesideLetter) - stroke;

    auto placed = [&](const eacp::Maths::Vec2& onLetter)
    {
        auto x = middle.x + (onLetter.x - 0.5) * width;
        auto y = middle.y + (onLetter.y - 0.5) * height;
        return PlatePoint {x * std::cos(turn) - y * std::sin(turn),
                           x * std::sin(turn) + y * std::cos(turn)};
    };

    for (auto& points: strokesOf(letter))
        for (auto index = 1; index < points.size(); ++index)
            addLine(placed(points[index - 1]), placed(points[index]), stroke);
}

void PlateCanvas::addWord(std::string_view word,
                          const PlatePoint& middle,
                          double typeSize)
{
    auto width = 0.0;

    for (auto letter: word)
        width += advanceOf(letter) * typeSize;

    auto left = middle.x - width / 2.0;

    for (auto letter: word)
    {
        auto advance = advanceOf(letter) * typeSize;
        addLetter(letter, {left + advance / 2.0, middle.y}, typeSize, 0.0);
        left += advance;
    }
}

void PlateCanvas::clipToDisc(double radius)
{
    clipRadius = radius;
}

void PlateCanvas::stopClipping()
{
    clipRadius = 0.0;
}

void PlateCanvas::paint(int rgb, int alpha)
{
    auto channels = std::array {rgb >> 16, (rgb >> 8) & 0xff, rgb & 0xff};

    for (auto row = shape.top; row < shape.bottom; ++row)
        for (auto column = shape.left; column < shape.right; ++column)
        {
            auto texel = row * size + column;
            auto share = shareOf(coverage[texel], alpha);
            coverage[texel] = 0;

            for (auto channel = std::size_t {}; channel < channels.size(); ++channel)
            {
                auto& held = colours[texel][channel];
                held = (std::uint8_t) (shareOf(channels[channel], share)
                                       + shareOf(held, opaque - share));
            }
        }

    shape = emptyBox();
}

void PlateCanvas::brighten(int rgb)
{
    auto channels = std::array {rgb >> 16, (rgb >> 8) & 0xff, rgb & 0xff};

    for (auto row = shape.top; row < shape.bottom; ++row)
        for (auto column = shape.left; column < shape.right; ++column)
        {
            auto texel = row * size + column;
            auto share = (int) coverage[texel];
            coverage[texel] = 0;

            for (auto channel = std::size_t {}; channel < channels.size(); ++channel)
            {
                auto& held = colours[texel][channel];
                held = (std::uint8_t) std::min(
                    held + shareOf(channels[channel], share), opaque);
            }
        }

    shape = emptyBox();
}

const std::array<std::uint8_t, 3>& PlateCanvas::colourAt(int column, int row) const
{
    return colours[row * size + column];
}

void PlateCanvas::addWhere(const PlatePoint& lowest,
                           const PlatePoint& highest,
                           double reach,
                           const auto& insideAt)
{
    constexpr auto softEdge = 1.0;

    // Settles values that lie halfway but for rounding.
    constexpr auto nudge = 1e-6;

    auto half = size / 2;
    auto texelAt = [&](double position)
    { return std::clamp((int) std::floor(position) + half, 0, size); };

    auto box = TexelBox {texelAt(lowest.x - reach - softEdge),
                         texelAt(lowest.y - reach - softEdge),
                         texelAt(highest.x + reach + 2.0 * softEdge),
                         texelAt(highest.y + reach + 2.0 * softEdge)};

    for (auto row = box.top; row < box.bottom; ++row)
        for (auto column = box.left; column < box.right; ++column)
        {
            auto point = PlatePoint {column + 0.5 - half, row + 0.5 - half};
            auto share = std::clamp(insideAt(point) + 0.5, 0.0, 1.0);

            if (clipRadius > 0.0)
                share *= std::clamp(clipRadius - lengthOf(point) + 0.5, 0.0, 1.0);

            auto covered = (std::uint8_t) (share * opaque + 0.5 + nudge);
            auto& held = coverage[row * size + column];
            held = std::max(held, covered);
        }

    shape.left = std::min(shape.left, box.left);
    shape.top = std::min(shape.top, box.top);
    shape.right = std::max(shape.right, box.right);
    shape.bottom = std::max(shape.bottom, box.bottom);
}
} // namespace blendiny::Render
