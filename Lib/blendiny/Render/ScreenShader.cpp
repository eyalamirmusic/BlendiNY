#include "ScreenShader.h"

#include "VertexDecoding.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
// The radiance of white. A white wall in the sun has about 0.9.
constexpr auto screenBrightness = 1.15f;

struct ScreenColours
{
    Float3 mixed(const Float& ofFirst, const Float& ofSecond) const
    {
        return first * ofFirst + second * ofSecond
               + third * (1.f - ofFirst - ofSecond);
    }

    Float3 first;
    Float3 second;
    Float3 third;
};

// Of a fragment, in metres and seconds.
struct ScreenPlace
{
    Float across;
    Float up;
    Float width;
    Float height;

    // The pixel's own size on the panel.
    Float pixelWidth;
    Float pixelHeight;

    Float seconds;

    // From 0 to 1.
    Float seed;
};

Float screenHash(const Float& column, const Float& row)
{
    auto x = fract(column * 0.1031f);
    auto y = fract(row * 0.1030f);
    auto z = fract(column * 0.0973f);
    auto stirred = x * (y + 33.33f) + y * (z + 33.33f) + z * (x + 33.33f);

    return fract((x + y + 2.f * stirred) * (z + stirred));
}

// The share of a pixel around `at` that lies between `from` and `to` of any repeat,
// where a repeat is 1 long.
Float shareBetween(const Float& at, const Float& pixel, float from, float to)
{
    constexpr auto smallestPixel = 1e-4f;

    auto lengthBefore = [&](const Float& distance)
    {
        auto repeats = floor(distance);
        return repeats * (to - from)
               + clamp(distance - repeats - from, 0.f, to - from);
    };

    auto length = max(pixel, smallestPixel);
    auto start = fract(at) - length * 0.5f;
    return (lengthBefore(start + length) - lengthBefore(start)) / length;
}

// To 1 where a pixel is too large to show single cells.
Float outgrowsCells(const Float& pixelInCells)
{
    return smoothstep(0.4f, 1.2f, pixelInCells);
}

Float3 gradientOf(const ScreenColours& colours, const ScreenPlace& place)
{
    constexpr auto drift = 0.17f;
    constexpr auto turnsPerSecond = 0.35f;

    auto sway = sin(place.seconds * turnsPerSecond + place.seed * 6.28f
                    + place.across / place.width * 2.f);
    auto level = place.up / place.height + drift * sway;
    auto lower = mix(colours.first, colours.second, smoothstep(0.f, 0.5f, level));

    return mix(lower, colours.third, smoothstep(0.5f, 1.f, level));
}

Float3 blocksOf(const ScreenColours& colours, const ScreenPlace& place)
{
    constexpr auto shareOfSecond = 0.45f;
    constexpr auto shareOfThird = 0.27f;
    constexpr auto halfGap = 0.03f;
    constexpr auto secondsPerChange = 9.f;
    constexpr auto startsChanging = 0.86f;

    auto cell = clamp(min(place.width, place.height) / 4.f, 0.8f, 4.f);
    auto numAcross = max(floor(place.width / cell + 0.5f), 1.f);
    auto numUp = max(floor(place.height / cell + 0.5f), 1.f);

    auto across = place.across / place.width * numAcross;
    auto up = place.up / place.height * numUp;
    auto pixelAcross = place.pixelWidth / place.width * numAcross;
    auto pixelUp = place.pixelHeight / place.height * numUp;

    auto column = floor(across) + floor(place.seed * 255.f) * 7.f;
    auto row = floor(up);
    auto clock = place.seconds / secondsPerChange + screenHash(column, row + 61.f);
    auto change = floor(clock);

    auto pickedAt = [&](const Float& number)
    {
        auto pick = screenHash(column + number * 31.f, row + number * 17.f);
        auto isSecond = select(pick < shareOfSecond, 1.f, 0.f);
        auto isFirst = select(pick > shareOfSecond + shareOfThird, 1.f, 0.f);
        return colours.mixed(isFirst, isSecond);
    };

    auto picked = mix(pickedAt(change),
                      pickedAt(change + 1.f),
                      smoothstep(startsChanging, 1.f, clock - change));
    auto average = colours.first * (1.f - shareOfSecond - shareOfThird)
                   + colours.second * shareOfSecond + colours.third * shareOfThird;
    auto shown = mix(picked, average, outgrowsCells(max(pixelAcross, pixelUp)));

    auto square = shareBetween(across, pixelAcross, halfGap, 1.f - halfGap)
                  * shareBetween(up, pixelUp, halfGap, 1.f - halfGap);
    return mix(colours.first, shown, square);
}

Float3 stripesOf(const ScreenColours& colours, const ScreenPlace& place)
{
    constexpr auto slant = 0.6f;
    constexpr auto repeatsPerSecond = 0.05f;

    auto repeat = clamp(min(place.width, place.height) * 0.8f, 0.6f, 9.f);
    auto along = (place.across + place.up * slant) / repeat
                 - place.seconds * repeatsPerSecond + place.seed;
    auto pixel = (place.pixelWidth + place.pixelHeight * slant) / repeat;

    return colours.mixed(shareBetween(along, pixel, 0.f, 1.f / 3.f),
                         shareBetween(along, pixel, 1.f / 3.f, 2.f / 3.f));
}

// Signs of 5 x 7 dots, each the same on its left as on its right.
Float3 tickerOf(const ScreenColours& colours, const ScreenPlace& place)
{
    constexpr auto rowsOfDots = 9.f;
    constexpr auto dotsPerSign = 6.f;
    constexpr auto signsPerColour = 8.f;
    constexpr auto shareOfGaps = 0.2f;
    constexpr auto shareOfLitDots = 0.56f;
    constexpr auto dotStart = 0.08f;
    constexpr auto dotEnd = 0.92f;
    constexpr auto signsPerSecond = 0.7f;
    constexpr auto signsBeforeRepeat = 4096.f;

    constexpr auto dotArea = (dotEnd - dotStart) * (dotEnd - dotStart);
    constexpr auto averageLit = (1.f - shareOfGaps) * shareOfLitDots * dotArea
                                * (dotsPerSign - 1.f) / dotsPerSign;

    auto dot = place.height / rowsOfDots;
    auto row = floor(place.up / dot);
    auto passed =
        fract(place.seconds * (signsPerSecond / signsBeforeRepeat) + place.seed)
        * (signsBeforeRepeat * dotsPerSign);
    auto along = place.across / dot + passed;
    auto column = floor(along);
    auto sign = floor(column / dotsPerSign);
    auto fromMiddle = abs(column - sign * dotsPerSign - 2.f);

    auto isGap = screenHash(sign, sign + 5.f) < shareOfGaps;
    auto isBetweenSigns = fromMiddle > 2.5f;
    auto isOn = screenHash(sign * 3.f + fromMiddle, row + 11.f) < shareOfLitDots;
    auto isLit = select(isGap || isBetweenSigns, 0.f, select(isOn, 1.f, 0.f));

    auto pixelAcross = place.pixelWidth / dot;
    auto pixelUp = place.pixelHeight / dot;
    auto shown = isLit * shareBetween(along, pixelAcross, dotStart, dotEnd)
                 * shareBetween(place.up / dot, pixelUp, dotStart, dotEnd);
    auto lit = mix(shown, averageLit, outgrowsCells(max(pixelAcross, pixelUp)));
    auto shareOfText = shareBetween(place.up / place.height,
                                    place.pixelHeight / place.height,
                                    1.f / rowsOfDots,
                                    1.f - 1.f / rowsOfDots);

    auto group = floor(sign / signsPerColour);
    auto isSecond = select(screenHash(group, group + 23.f) < 0.6f, 1.f, 0.f);
    auto ink = mix(colours.third, colours.second, isSecond);

    return mix(colours.first, ink, lit * shareOfText);
}

Bool isPattern(const Float& code, ScreenPattern pattern)
{
    return abs(code - (float) pattern) < 0.5f;
}
} // namespace

ScreenShader::ScreenShader()
{
    compile();
}

void ScreenShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, viewProjection, seconds)
    light.visit(visitor);
}

void ScreenShader::define()
{
    auto position = vertexInput(&ScreenVertex::position);
    auto onPanel = varying(vertexInput(&ScreenVertex::onPanel));
    auto panelSize = varying(vertexInput(&ScreenVertex::panelSize));
    auto firstAndPattern = vertexInput(&ScreenVertex::firstColourAndPattern);
    auto secondAndSeed = vertexInput(&ScreenVertex::secondColourAndSeed);
    auto third = vertexInput(&ScreenVertex::thirdColour);

    auto clipPosition = viewProjection * float4(position, 1.f);
    setPosition(clipPosition);

    auto pixel = abs(dfdx(onPanel)) + abs(dfdy(onPanel));
    auto place = ScreenPlace {.across = onPanel.x(),
                              .up = onPanel.y(),
                              .width = panelSize.x(),
                              .height = panelSize.y(),
                              .pixelWidth = pixel.x(),
                              .pixelHeight = pixel.y(),
                              .seconds = seconds,
                              .seed = varying(secondAndSeed.w())};
    auto colours =
        ScreenColours {.first = varying(linearFromSrgb(firstAndPattern.xyz())),
                       .second = varying(linearFromSrgb(secondAndSeed.xyz())),
                       .third = varying(linearFromSrgb(third.xyz()))};

    auto pattern = varying(firstAndPattern.w() * 255.f);
    auto shown = select(isPattern(pattern, ScreenPattern::Blocks),
                        blocksOf(colours, place),
                        gradientOf(colours, place));
    shown = select(isPattern(pattern, ScreenPattern::Stripes),
                   stripesOf(colours, place),
                   shown);
    shown = select(
        isPattern(pattern, ScreenPattern::Ticker), tickerOf(colours, place), shown);

    constexpr auto alphaOfWhatShinesByItself = 0.f;
    setFragment(float4(light.throughAir(shown * screenBrightness,
                                        varying(position),
                                        varying(clipPosition.w())),
                       alphaOfWhatShinesByItself));
}
} // namespace blendiny::Render
