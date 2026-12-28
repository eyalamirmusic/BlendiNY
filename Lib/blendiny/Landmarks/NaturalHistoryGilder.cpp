#include "Metropolitan.h"
#include "NaturalHistory.h"
#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace blendiny::Landmarks::NaturalHistory
{
namespace
{
using eacp::Maths::Vec3;

// The curves, heights and colours are from districts/amnh.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto wallTop = 34.39f;

// Behind the deepest glass of the front.
constexpr auto coreFront = -3.f;
constexpr auto pinkGranite = Shapes::SrgbColour {0xdb, 0xc9, 0xb9};
constexpr auto darkFrame = Shapes::SrgbColour {0x47, 0x41, 0x3a};

// Its front on Columbus Avenue faces its +z, with uptown to the left.
Frame gilderPlace()
{
    return {{17.91f, -94.53f}, eacp::Maths::radians(180.f)};
}

Vec3 inMuseum(const Vec3& point)
{
    auto [x, z] = gilderPlace().toWorld({point.x, point.z});
    return {x, point.y, z};
}

float limited(float value)
{
    return std::clamp(value, 0.f, 1.f);
}

float eased(float value)
{
    auto share = limited(value);
    return share * share * (3.f - 2.f * share);
}

float atriumGlassAt(float x)
{
    return -1.661f + 0.01657f * x * x;
}

// The stone on one side of the atrium: -1 is uptown and 1 downtown.
struct StoneSide
{
    bool isUptown() const { return side < 0.f; }

    // The edge of the atrium, which narrows and closes at the top.
    float jambAt(float height) const
    {
        auto top = limited((height - 29.372f) / 5.018f);
        auto width = 4.686f + 3.428f * (1.f - eased((height - 5.371f) / 10.66f))
                     + 2.791f * eased((height - 19.23f) / 11.61f) + side * 0.296f
                     + 0.413f * std::cos(height * 0.259f - 0.817f);

        return width * std::sqrt(std::max(0.f, 1.f - std::pow(top, 3.61f)));
    }

    // From the atrium's edge at 0 to the end of the wall at 1.
    float across(float share, float height) const
    {
        auto end = isUptown()
                       ? 25.406f + 1.845f * limited((height - 3.242f) / 3.196f)
                       : 23.104f;
        return side * std::lerp(jambAt(height), end, share);
    }

    float depthAt(float x, float height) const
    {
        auto out = std::abs(x);
        auto upper = limited((height - 3.51f) / 4.81f);
        auto wave = 0.205f + side * 0.007f * limited(out * 0.257f);

        return 1.272f + 0.862f * std::cos(wave * (out - 6.419f))
               + upper
                     * (1.217f * std::cos(0.214f * out - 0.817f)
                        + 0.396f * std::sin(height * 0.23f + x * 0.124f))
               - 0.2f * (1.f - upper)
               + 0.23f * std::cos(out * 0.466f + side * 0.461f)
               - 0.169f * upper * std::cos(height * 0.39f);
    }

    float side = 1.f;
};

Shapes::SrgbColour stoneIn(float light, float height)
{
    auto share = light * (0.76f + 0.24f * limited((height - 1.205f) / 2.218f));
    auto shaded = [&](std::uint8_t channel)
    { return (std::uint8_t) ((float) channel * share); };

    return {shaded(pinkGranite.red),
            shaded(pinkGranite.green),
            shaded(pinkGranite.blue)};
}

struct Share
{
    Share operator+(const Share& other) const
    {
        return {across + other.across, up + other.up};
    }

    Share operator-(const Share& other) const
    {
        return {across - other.across, up - other.up};
    }

    Share operator*(float scale) const { return {across * scale, up * scale}; }

    float across = 0.f;
    float up = 0.f;
};

// The corners of a window, as shares of its part of the wall.
using WindowCorners = std::array<Share, 8>;

constexpr auto uptownWindows = std::array {WindowCorners {{{.099f, .088f},
                                                           {.437f, .039f},
                                                           {.839f, .044f},
                                                           {.842f, .418f},
                                                           {.482f, .596f},
                                                           {.281f, .867f},
                                                           {.111f, .77f},
                                                           {.093f, .498f}}},
                                           WindowCorners {{{.139f, .399f},
                                                           {.442f, .172f},
                                                           {.819f, .148f},
                                                           {.888f, .441f},
                                                           {.805f, .616f},
                                                           {.412f, .748f},
                                                           {.169f, .89f},
                                                           {.097f, .68f}}},
                                           WindowCorners {{{.112f, .477f},
                                                           {.437f, .149f},
                                                           {.822f, .163f},
                                                           {.909f, .417f},
                                                           {.856f, .746f},
                                                           {.519f, .616f},
                                                           {.146f, .771f},
                                                           {.074f, .655f}}},
                                           WindowCorners {{{.139f, .206f},
                                                           {.483f, .123f},
                                                           {.879f, .207f},
                                                           {.908f, .449f},
                                                           {.851f, .687f},
                                                           {.562f, .939f},
                                                           {.211f, .874f},
                                                           {.119f, .606f}}},
                                           WindowCorners {{{.207f, .421f},
                                                           {.508f, .331f},
                                                           {.819f, .219f},
                                                           {.842f, .416f},
                                                           {.781f, .739f},
                                                           {.479f, .886f},
                                                           {.208f, .858f},
                                                           {.162f, .663f}}}};

constexpr auto downtownWindows = std::array {WindowCorners {{{.131f, .124f},
                                                             {.458f, .063f},
                                                             {.903f, .107f},
                                                             {.911f, .401f},
                                                             {.714f, .884f},
                                                             {.426f, .753f},
                                                             {.215f, .516f},
                                                             {.122f, .336f}}},
                                             WindowCorners {{{.149f, .291f},
                                                             {.493f, .174f},
                                                             {.836f, .239f},
                                                             {.884f, .594f},
                                                             {.867f, .732f},
                                                             {.617f, .848f},
                                                             {.284f, .642f},
                                                             {.106f, .472f}}},
                                             WindowCorners {{{.121f, .386f},
                                                             {.464f, .233f},
                                                             {.817f, .126f},
                                                             {.882f, .547f},
                                                             {.812f, .823f},
                                                             {.493f, .699f},
                                                             {.176f, .863f},
                                                             {.079f, .698f}}},
                                             WindowCorners {{{.163f, .313f},
                                                             {.462f, .138f},
                                                             {.861f, .273f},
                                                             {.865f, .582f},
                                                             {.797f, .884f},
                                                             {.396f, .735f},
                                                             {.194f, .712f},
                                                             {.121f, .496f}}},
                                             WindowCorners {{{.273f, .344f},
                                                             {.554f, .36f},
                                                             {.792f, .187f},
                                                             {.906f, .408f},
                                                             {.818f, .654f},
                                                             {.521f, .703f},
                                                             {.361f, .821f},
                                                             {.243f, .567f}}}};

constexpr auto uptownLevels =
    std::array {0.121f, 8.61f, 14.829f, 21.972f, 29.448f, wallTop};
constexpr auto downtownLevels =
    std::array {-1.718f, 8.371f, 15.319f, 21.732f, 28.111f, wallTop};

// A smooth closed curve through the corners.
Share alongWindow(const WindowCorners& corners, float share)
{
    constexpr auto tension = 0.361f;

    auto numCorners = (int) corners.size();
    auto place = share * (float) numCorners;
    auto first = (int) place;
    auto t = place - (float) first;
    auto corner = [&](int offset)
    { return corners[(std::size_t) ((first + offset + numCorners) % numCorners)]; };

    auto from = corner(0);
    auto to = corner(1);
    auto leaving = (to - corner(-1)) * tension;
    auto arriving = (corner(2) - from) * tension;

    return from
           + (leaving
              + ((to - from) * 3.f - leaving * 2.f - arriving
                 + ((from - to) * 2.f + leaving + arriving) * t)
                    * t)
                 * t;
}

// One window and the stone around it, from one storey's edge to the next.
struct WindowPart
{
    static constexpr auto stepsPerSide = 7;
    static constexpr auto numPoints = 4 * stepsPerSide;
    static constexpr auto glassDepth = 0.833f;

    Share middle() const
    {
        auto sum = Share {};

        for (auto corner: corners)
            sum = sum + corner;

        return sum * (1.f / (float) corners.size());
    }

    // The steps next to a corner are short, so that its shading stays there.
    static Share onBorder(int point)
    {
        constexpr auto cornerStep = 0.008f;
        constexpr auto numWideSteps = (float) (stepsPerSide - 2);

        auto step = point % stepsPerSide;
        auto along = step == 0 ? 0.f
                               : cornerStep
                                     + (1.f - 2.f * cornerStep) * (float) (step - 1)
                                           / numWideSteps;

        switch (point / stepsPerSide)
        {
            case 0:
                return {along, 0.f};
            case 1:
                return {1.f, along};
            case 2:
                return {1.f - along, 1.f};
            default:
                return {0.f, 1.f - along};
        }
    }

    Vec3 onWall(const Share& share, float inwards) const
    {
        auto height = std::lerp(bottom, top, share.up);
        auto x = stone.across(share.across, height);
        return {x, height, stone.depthAt(x, height) - inwards};
    }

    // Shrinks the window's outline towards its middle.
    Share onOutline(int point, float acrossShrink, float upShrink) const
    {
        auto at = alongWindow(corners, (float) point / (float) numPoints);
        auto inwards = middle() - at;
        return at + Share {inwards.across * acrossShrink, inwards.up * upShrink};
    }

    // Counter-clockwise, seen from the street.
    template <typename Action>
    void addRow(Loft& loft, Shapes::SrgbColour colour, const Action& pointAt) const
    {
        for (auto index = 0; index < numPoints; ++index)
        {
            auto point = stone.isUptown() ? (numPoints - index) % numPoints : index;
            loft.points.add({pointAt(point), colour});
        }
    }

    Solid solid() const
    {
        auto loft =
            Loft {.pointsPerRow = numPoints, .rowsAreRings = true, .hasCaps = true};
        auto height = std::lerp(bottom, top, 0.5f);
        auto plain = stoneIn(1.f, height);

        auto addBorder = [&](bool isBack)
        {
            addRow(loft,
                   plain,
                   [&](int point)
                   {
                       auto at = onWall(onBorder(point), 0.f);
                       return isBack ? Vec3 {at.x, at.y, coreFront - 0.3f} : at;
                   });
        };

        addBorder(true);
        addBorder(false);
        addBorder(false);
        addRow(loft,
               plain,
               [&](int point)
               {
                   auto border = onBorder(point);
                   auto outline = onOutline(point, 0.f, 0.f);
                   return onWall(border + (outline - border) * 0.5f, 0.f);
               });

        struct Reveal
        {
            float across = 0.f;
            float up = 0.f;
            float depth = 0.f;
            float light = 1.f;
        };

        for (auto [across, up, depth, light]:
             {Reveal {0.f, 0.f, 0.f, 1.f},
              Reveal {0.023f, 0.054f, 0.095f, 0.93f},
              Reveal {0.038f, 0.084f, 0.341f, 0.75f},
              Reveal {0.051f, 0.115f, glassDepth, 0.5f}})
            addRow(loft,
                   stoneIn(light, height),
                   [&](int point)
                   { return onWall(onOutline(point, across, up), depth); });

        for (auto shrink: {0.f, 0.5f, 1.f})
            addRow(loft, glass, [&](int point) { return onGlass(point, shrink); });

        return {.shape = std::move(loft), .colour = plain};
    }

    Vec3 onGlass(int point, float shrink) const
    {
        auto edge = onOutline(point, 0.051f, 0.115f);
        return onWall(edge + (middle() - edge) * shrink, glassDepth);
    }

    // Mullions, and one transom, as far as the glass reaches.
    void addBars(eacp::Vector<ThinBar>& bars) const
    {
        constexpr auto closest = 7.56f;
        constexpr auto spacing = 2.046f;
        constexpr auto wallEnd = 27.f;

        for (auto x = closest; x < wallEnd; x += spacing)
        {
            auto at = [&](float height)
            { return Vec3 {x * stone.side, height, 0.f}; };
            addRuns(bars, at(0.f), &Vec3::x, &Vec3::y);
        }

        auto transom = std::lerp(bottom, top, middle().up) + 0.214f;
        addRuns(bars, {0.f, transom, 0.f}, &Vec3::y, &Vec3::x);
    }

    // Across the glass where `fixed` is as in `at`, along the other axis.
    void addRuns(eacp::Vector<ThinBar>& bars,
                 const Vec3& at,
                 float Vec3::* fixed,
                 float Vec3::* along) const
    {
        constexpr auto shortest = 0.17f;
        constexpr auto longest = 2.4f;

        auto crossings = eacp::Vector<float> {};

        for (auto point = 0; point < numPoints; ++point)
        {
            auto from = onGlass(point, 0.f);
            auto to = onGlass((point + 1) % numPoints, 0.f);

            if ((from.*fixed < at.*fixed) == (to.*fixed < at.*fixed))
                continue;

            auto share = (at.*fixed - from.*fixed) / (to.*fixed - from.*fixed);
            crossings.add(std::lerp(from.*along, to.*along, share));
        }

        std::ranges::sort(crossings);

        for (auto run = 1; run < crossings.size(); run += 2)
        {
            auto low = crossings[run - 1];
            auto length = crossings[run] - low;

            if (length < shortest)
                continue;

            auto onRun = [&](float share)
            {
                constexpr auto proud = 0.14f;
                auto point = at;
                point.*along = low + length * share;
                point.z = stone.depthAt(point.x, point.y) - glassDepth + proud;
                return inMuseum(point);
            };

            auto numBars = (int) std::ceil(length / longest);

            for (auto bar = 0; bar < numBars; ++bar)
                bars.add({.from = onRun((float) bar / (float) numBars),
                          .to = onRun((float) (bar + 1) / (float) numBars),
                          .thickness = 0.1f,
                          .farThickness = {},
                          .colour = darkFrame,
                          .isRound = false,
                          .facing = {0.f, 0.f, -1.f}});
        }
    }

    StoneSide stone;
    WindowCorners corners;
    float bottom = 0.f;
    float top = 0.f;
};

// An upright wall whose front bends, with the points of its foot and of its top from
// left to right.
Solid bentWall(const eacp::Vector<Vec3>& foot,
               const eacp::Vector<Vec3>& top,
               Shapes::SrgbColour colour)
{
    // As many points behind as in front, and far enough, put the middle of its flat
    // ends inside the bends.
    constexpr auto back = -5.f;

    auto numInFront = foot.size();
    auto loft =
        Loft {.pointsPerRow = 2 * numInFront, .rowsAreRings = true, .hasCaps = true};

    for (auto* row: {&foot, &top})
    {
        for (auto& point: *row)
            loft.points.add({point});

        for (auto index = numInFront - 1; index >= 0; --index)
        {
            auto point = (*row)[index];
            point.z = back;
            loft.points.add({point});
        }
    }

    return {.shape = std::move(loft), .colour = colour};
}

// From the left end of the stone to its right one, at one height. It has the corners
// of the windows' parts, so that it meets them without a gap.
eacp::Vector<Vec3> frontOf(const StoneSide& wall, float height)
{
    constexpr auto numEdges = WindowPart::stepsPerSide;
    auto points = eacp::Vector<Vec3> {};

    for (auto edge = 0; edge <= numEdges; ++edge)
    {
        auto share = edge == numEdges ? 1.f : WindowPart::onBorder(edge).across;
        auto x = wall.across(wall.isUptown() ? 1.f - share : share, height);
        points.add({x, height, wall.depthAt(x, height)});
    }

    return points;
}

// Over both sides, where the stone closes the atrium.
Solid parapet()
{
    auto foot = frontOf(StoneSide {-1.f}, wallTop);

    // Both sides start in the middle.
    foot.pop_back();
    foot.addFrom(frontOf(StoneSide {1.f}, wallTop));

    auto top = foot;

    for (auto& point: top)
    {
        auto falling = std::cos(limited(std::abs(point.x) * 0.067f)
                                * eacp::Maths::radians(90.f));
        point.y += 0.05f + 1.361f * falling * falling;
    }

    return bentWall(foot, top, pinkGranite);
}

void addStone(Landmark& landmark, eacp::Vector<Solid>& solids)
{
    for (auto side: {-1.f, 1.f})
    {
        auto wall = StoneSide {side};
        auto& levels = wall.isUptown() ? uptownLevels : downtownLevels;
        auto& windows = wall.isUptown() ? uptownWindows : downtownWindows;

        for (auto storey = std::size_t {}; storey < windows.size(); ++storey)
        {
            auto part = WindowPart {
                wall, windows[storey], levels[storey], levels[storey + 1]};
            solids.add(part.solid());
            part.addBars(landmark.thinBars);
        }

        auto plinthTop = frontOf(wall, levels.front());
        auto plinthFoot = plinthTop;

        for (auto& point: plinthFoot)
            point.y = belowTheGround;

        solids.add(bentWall(plinthFoot, plinthTop, stoneIn(1.f, belowTheGround)));
    }

    solids.add(parapet());
}

void addAtrium(Landmark& landmark, eacp::Vector<Solid>& solids)
{
    constexpr auto numEdges = 12;
    constexpr auto halfWidth = 9.6f;
    constexpr auto foot = 4.22f;

    auto lower = eacp::Vector<Vec3> {};
    auto upper = eacp::Vector<Vec3> {};

    for (auto edge = 0; edge <= numEdges; ++edge)
    {
        auto x = halfWidth * (2.f * (float) edge / (float) numEdges - 1.f);
        lower.add({x, foot, atriumGlassAt(x)});
        upper.add({x, wallTop - 0.02f, atriumGlassAt(x)});
    }

    solids.add(bentWall(lower, upper, glass));

    auto addBar = [&](const Vec3& from, const Vec3& to)
    {
        landmark.thinBars.add({.from = inMuseum(from),
                               .to = inMuseum(to),
                               .thickness = 0.13f,
                               .farThickness = {},
                               .colour = darkFrame,
                               .isRound = false,
                               .facing = {0.f, 0.f, -1.f}});
    };

    auto beforeGlass = [](float x, float height)
    { return Vec3 {x, height, atriumGlassAt(x) + 0.05f}; };

    for (auto mullion = -5; mullion <= 5; ++mullion)
    {
        auto x = 1.574f * (float) mullion;
        addBar(beforeGlass(x, foot), beforeGlass(x, wallTop - 0.05f));
    }

    constexpr auto barsPerTransom = 4;

    for (auto transom = 0; transom < 10; ++transom)
        for (auto bar = 0; bar < barsPerTransom; ++bar)
        {
            auto height = 5.42f + 2.936f * (float) transom;
            auto xAt = [](int end)
            {
                return halfWidth
                       * (2.f * (float) end / (float) barsPerTransom - 1.f);
            };
            addBar(beforeGlass(xAt(bar), height), beforeGlass(xAt(bar + 1), height));
        }
}

void addGilderEntrance(eacp::Vector<Solid>& solids)
{
    constexpr auto iron = Shapes::SrgbColour {0x4c, 0x49, 0x40};
    constexpr auto doorBronze = Shapes::SrgbColour {0x8d, 0x70, 0x4a};
    constexpr auto canopy = Shapes::SrgbColour {0x97, 0x86, 0x76};
    constexpr auto canopyEdge = Shapes::SrgbColour {0xa7, 0x96, 0x77};
    constexpr auto floor = 1.433f;
    constexpr auto floorDepth = 5.4f;

    Metropolitan::addBlocks(
        solids,
        {{{0.f, (belowTheGround + floor) * 0.5f, 2.9f - floorDepth * 0.5f},
          {17.8f, floor - belowTheGround, floorDepth},
          Metropolitan::trim},
         {{0.f, 3.2f, 0.1f}, {17.4f, 3.7f, 4.f}, glass},
         {{0.f, 4.9f, 0.1f}, {17.4f, 0.4f, 4.3f}, iron},
         {{0.f, 5.459f, 5.256f}, {10.08f, 0.287f, 0.071f}, canopyEdge}});

    for (auto door = 0; door < 4; ++door)
    {
        auto x = 3.556f * ((float) door - 1.5f);

        for (auto side: {-1.f, 1.f})
            Metropolitan::addBlocks(
                solids,
                {{{x + side * 0.871f, 1.58f, 2.16f},
                  {1.633f, 0.3f, 0.1f},
                  doorBronze},
                 {{x + side * 0.871f, 4.148f, 2.16f},
                  {1.653f, 0.124f, 0.1f},
                  doorBronze},
                 {{x + side * 1.732f, 3.1f, 2.16f}, {0.14f, 3.6f, 0.2f}, iron}});

        addBox(solids, {x, 3.f, 2.16f}, {0.16f, 3.1f, 0.14f}, doorBronze);
    }

    struct Canopy
    {
        float height = 0.f;
        float depth = 0.f;
    };

    auto x = -1.5f * 5.031f;

    for (auto [height, depth]: {Canopy {5.685f, 4.451f},
                                Canopy {5.387f, 5.209f},
                                Canopy {5.387f, 5.209f},
                                Canopy {5.451f, 4.451f}})
    {
        Metropolitan::addBlocks(
            solids,
            {{{x, height, depth * 0.5f - 0.177f}, {5.026f, 0.219f, depth}, canopy},
             {{x, height + 0.064f, depth}, {5.031f, 0.236f, 0.086f}, canopyEdge}});
        x += 5.031f;
    }
}

// The rest of the building, behind the front.
void addCore(eacp::Vector<Solid>& solids)
{
    constexpr auto back = -27.163f;
    constexpr auto roof = Shapes::SrgbColour {0xa6, 0x9c, 0x90};

    Metropolitan::addBlocks(
        solids,
        {{{-1.137f, (belowTheGround + 34.298f) * 0.5f, (coreFront + back) * 0.5f},
          {48.46f, 34.298f - belowTheGround, coreFront - back},
          pinkGranite},
         {{-1.137f, 34.171f, -15.2f}, {48.4f, 0.344f, 25.1f}, roof}});

    for (auto unit = 0; unit < 4; ++unit)
    {
        auto x = 9.182f * (float) unit - 13.751f;
        Metropolitan::addBlocks(
            solids,
            {{{x, 35.239f, -17.576f}, {8.976f, 1.874f, 8.436f}, {0xa5, 0x9d, 0x93}},
             {{x, 36.238f, -17.566f},
              {9.028f, 0.137f, 8.477f},
              {0xc1, 0xb5, 0xa1}}});
    }
}

World::Ring streetWall()
{
    constexpr auto atEyes = 2.f;
    constexpr auto back = -27.163f;

    auto ring = World::Ring {};
    auto place = gilderPlace();

    for (auto side: {-1.f, 1.f})
        for (auto& point: frontOf(StoneSide {side}, atEyes))
            ring.add(place.toWorld({point.x, point.z}));

    ring.add(place.toWorld({23.1f, back}));
    ring.add(place.toWorld({-25.4f, back}));
    return Towers::wound(ring);
}
} // namespace

void addGilderCenter(Landmark& landmark)
{
    auto group = SolidGroup {};
    group.places.add(gilderPlace());

    addCore(group.solids);
    addStone(landmark, group.solids);
    addAtrium(landmark, group.solids);
    addGilderEntrance(group.solids);

    landmark.solidGroups.add(std::move(group));
    landmark.streetWalls.add(streetWall());
}
} // namespace blendiny::Landmarks::NaturalHistory
