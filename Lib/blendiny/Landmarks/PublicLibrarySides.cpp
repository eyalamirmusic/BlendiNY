#include "PublicLibrary.h"

#include "TierStack.h"

#include <cmath>
#include <numbers>
#include <utility>

namespace blendiny::Landmarks::PublicLibrary
{
namespace
{
// The plan, heights and colours are from districts/library.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto halfTurn = std::numbers::pi_v<float>;
constexpr auto numWindowSteps = 8;

constexpr auto flankMiddle = -2.721f;
constexpr auto flankLength = 81.574f;
constexpr auto flankPitch = 7.218f;
constexpr auto numFlankBays = 11;

constexpr auto backLength = 118.4f;
constexpr auto backPitch = 9.81f;
constexpr auto numBackBays = 9;

// Each has its axis in the wall's face, at the wall's middle, and is turned outwards.
eacp::Vector<Frame> flankFrames()
{
    return {{{-flankWall, flankMiddle}, -halfTurn * 0.5f},
            {{flankWall, flankMiddle}, halfTurn * 0.5f}};
}

Frame backFrame()
{
    return {{0.f, backWall}, halfTurn};
}

Frame alongWall(const Frame& wall, float across)
{
    return {wall.toWorld({across, 0.f}), wall.turn};
}

eacp::Vector<Frame> evenlySpaced(const Frame& wall, int count, float pitch)
{
    auto places = eacp::Vector<Frame> {};

    for (auto index = 0; index < count; ++index)
        places.add(
            alongWall(wall, ((float) index - (float) (count - 1) * 0.5f) * pitch));

    return places;
}

eacp::Vector<Frame> flankBays()
{
    auto places = eacp::Vector<Frame> {};

    for (auto& flank: flankFrames())
        for (auto& bay: evenlySpaced(flank, numFlankBays, flankPitch))
            places.add(bay);

    return places;
}

// An upright or a level bar on a wall, which is only drawn close by. Its ends are
// measured from the place.
void addWindowBar(Landmark& landmark,
                  const Frame& place,
                  const eacp::Maths::Vec3& from,
                  const eacp::Maths::Vec3& to,
                  float thickness)
{
    auto placed = [](const Frame& frame, const eacp::Maths::Vec3& local)
    {
        auto [x, z] = frame.toWorld({local.x, local.z});
        return eacp::Maths::Vec3 {x, local.y, z};
    };

    landmark.thinBars.add(
        {.from = placed(place, from),
         .to = placed(place, to),
         .thickness = thickness,
         .farThickness = 0.f,
         .colour = bronze,
         .isRound = false,
         .facing = placed({.centre = {}, .turn = place.turn}, {0.f, 0.f, 1.f})});
}

struct ArchedWindow
{
    float springing() const { return top - width * 0.5f; }

    float foot = 0.f;
    float top = 0.f;
    float width = 0.f;

    // Of its moulding.
    float proud = 0.f;
};

// The moulding slopes back to the wall from its inner edge.
void addArchedWindow(eacp::Vector<Solid>& solids, const ArchedWindow& window)
{
    constexpr auto mouldingWidth = 0.42f;
    constexpr auto inTheWall = -0.1f;

    solids.add({.shape = archedPanel({.foot = window.foot,
                                      .width = window.width,
                                      .height = window.top - window.foot,
                                      .steps = numWindowSteps}),
                .colour = glass});

    auto moulding = mouldingAround({.foot = window.foot,
                                    .springing = window.springing(),
                                    .radius = window.width * 0.5f,
                                    .width = mouldingWidth,
                                    .wall = 0.f,
                                    .proud = window.proud,
                                    .steps = numWindowSteps});
    moulding.section = {{0.f, inTheWall, {}},
                        {0.f, window.proud, {}},
                        {mouldingWidth, inTheWall, {}}};
    solids.add({.shape = std::move(moulding), .colour = chalk});
}

// The tall windows of the upper floor, alike on the flanks and the back.
void addUpperWindows(Landmark& landmark)
{
    constexpr auto window = ArchedWindow {
        .foot = 19.437f, .top = 30.325f, .width = 5.427f, .proud = 0.35f};
    constexpr auto barDepth = 0.1f;

    auto windows = SolidGroup {
        .places = evenlySpaced(backFrame(), numBackBays, backPitch), .solids = {}};

    for (auto& bay: flankBays())
        windows.places.add(bay);

    addArchedWindow(windows.solids, window);
    addBlocks(windows.solids,
              {{{0.f, 19.307f, 0.199f}, {5.983f, 0.336f, 0.719f}, chalk},
               {{0.f, 30.46f, 0.367f}, {0.583f, 0.71f, 0.436f}, white}});

    for (auto& place: windows.places)
    {
        for (auto bar = -2; bar <= 2; ++bar)
        {
            auto x = 0.892f * (float) bar;
            auto radius = window.width * 0.5f;
            auto top = window.springing() + std::sqrt(radius * radius - x * x);
            addWindowBar(landmark,
                         place,
                         {x, window.foot, barDepth},
                         {x, top, barDepth},
                         0.09f);
        }

        for (auto level = 0; level < 5; ++level)
        {
            auto y = 19.5f + 2.018f * (float) level;
            addWindowBar(
                landmark, place, {-2.75f, y, barDepth}, {2.75f, y, barDepth}, 0.09f);
        }
    }

    landmark.solidGroups.add(std::move(windows));
}

// An arched window with a low one above it.
void addLowerFlankWindows(Landmark& landmark)
{
    constexpr auto window = ArchedWindow {
        .foot = 4.132f, .top = 11.424f, .width = 4.879f, .proud = 0.34f};
    constexpr auto barDepth = 0.1f;

    auto windows = SolidGroup {.places = flankBays(), .solids = {}};
    addArchedWindow(windows.solids, window);
    addBlocks(windows.solids,
              {{{0.f, 14.273f, 0.f}, {3.611f, 3.1f, 0.12f}, glass},
               {{0.f, 12.619f, 0.13f}, {4.393f, 0.23f, 0.539f}, chalk},
               {{0.f, 16.042f, 0.123f}, {4.393f, 0.277f, 0.513f}, chalk}});

    for (auto& place: windows.places)
    {
        addWindowBar(landmark,
                     place,
                     {-2.5f, 9.074f, barDepth},
                     {2.5f, 9.074f, barDepth},
                     0.12f);
        addWindowBar(
            landmark, place, {0.f, 12.7f, barDepth}, {0.f, 15.95f, barDepth}, 0.09f);

        for (auto x: {-0.803f, 0.803f})
            addWindowBar(
                landmark, place, {x, 4.1f, barDepth}, {x, 9.1f, barDepth}, 0.09f);
    }

    landmark.solidGroups.add(std::move(windows));

    auto basement = SolidGroup {};

    for (auto& flank: flankFrames())
        for (auto side: {-1.f, 1.f})
            for (auto bay = 1; bay <= numFlankBays / 2; ++bay)
                basement.places.add(
                    alongWall(flank, side * flankPitch * (float) bay));

    addBlocks(basement.solids,
              {{{0.f, 1.272f, 0.f}, {3.61f, 1.29f, 0.164f}, glass}});
    landmark.solidGroups.add(std::move(basement));
}

// The doors in the middle of the flanks.
void addPortals(Landmark& landmark)
{
    constexpr auto dark = Shapes::SrgbColour {0x26, 0x1f, 0x1a};
    constexpr auto green = Shapes::SrgbColour {0x40, 0x58, 0x4b};
    constexpr auto lampLight = Shapes::SrgbColour {0xff, 0xef, 0xc9};
    constexpr auto pedimentFoot = 5.08f;

    auto portal = SolidGroup {.places = flankFrames(), .solids = {}};
    auto& solids = portal.solids;

    addBlocks(solids,
              {{{0.f, 1.91f, 0.231f}, {5.82f, 5.02f, 0.53f}, mist},
               {{0.f, 1.73f, 0.519f}, {4.374f, 4.66f, 0.104f}, dark},
               {{0.f, 2.075f, 0.536f}, {4.19f, 3.734f, 0.1f}, glass},
               {{0.f, 2.874f, 0.613f}, {4.201f, 0.102f, 0.159f}, bronze},
               {{0.f, 4.095f, 0.452f}, {5.04f, 0.168f, 0.873f}, shadow},
               {{0.f, 4.52f, 0.484f}, {6.618f, 0.618f, 1.19f}, chalk},
               {{0.f, 4.934f, 0.682f}, {6.991f, 0.293f, 1.219f}, mist}});

    for (auto bar = -2; bar <= 2; ++bar)
        addBlocks(solids,
                  {{{1.063f * (float) bar, 1.995f, 0.602f},
                    {0.097f, 4.075f, 0.121f},
                    bronze}});

    for (auto side: {-1.f, 1.f})
        addBlocks(solids,
                  {{{2.747f, 1.88f, 0.437f}, {0.735f, 4.96f, 0.691f}, mist},
                   {{2.747f, 0.045f, 0.492f}, {0.876f, 1.289f, 0.814f}, buff},
                   {{2.747f, 4.026f, 0.514f}, {0.924f, 0.336f, 0.898f}, mist},
                   {{3.227f, 2.476f, 0.357f}, {0.48f, 0.752f, 0.292f}, green},
                   {{3.227f, 2.481f, 0.528f}, {0.311f, 0.534f, 0.081f}, lampLight}},
                  side);

    solids.add({.shape = gable({{0.f, pedimentFoot, 0.682f}, 6.99f, 1.19f},
                               1.35f,
                               Ridge::outwards),
                .colour = chalk});
    solids.add({.shape = gable({{0.f, pedimentFoot, 0.682f}, 5.2f, 1.25f},
                               0.98f,
                               Ridge::outwards),
                .colour = buff});

    landmark.solidGroups.add(std::move(portal));
}

// The level bands and the corner piers of a wall as long as `length`.
void addCourses(eacp::Vector<Solid>& solids, float length)
{
    constexpr auto pierTop = 31.95f;
    constexpr auto pierHeight = pierTop - belowTheSidewalks;

    for (auto y: {2.1f, 17.62f, 18.04f, 31.37f, 32.74f})
        addBlocks(solids,
                  {{{0.f, y, 0.011f}, {length + 0.34f, 0.363f, 0.718f}, chalk}});

    for (auto side: {-1.f, 1.f})
        addBlocks(solids,
                  {{{length * 0.5f - 0.43f, pierTop - pierHeight * 0.5f, 0.137f},
                    {0.907f, pierHeight, 0.359f},
                    mist}},
                  side);
}

void addFlankCourses(Landmark& landmark)
{
    auto courses = SolidGroup {.places = flankFrames(), .solids = {}};
    addCourses(courses.solids, flankLength);
    addBlocks(
        courses.solids,
        {{{0.f, 4.074f, 0.226f}, {flankLength - 1.8f, 0.268f, 0.746f}, chalk}});
    landmark.solidGroups.add(std::move(courses));
}

// The tall slits that light the book stacks, between narrow piers on one long pane.
void addStackWindows(eacp::Vector<Solid>& solids)
{
    constexpr auto numSlits = 61;
    constexpr auto slitPitch = 1.461f;
    constexpr auto slitWidth = 0.93f;
    constexpr auto width = (float) numSlits * slitPitch;

    addBlocks(solids, {{{0.f, 10.05f, 0.105f}, {width, 14.5f, 0.41f}, glass}});

    for (auto level = 1; level < 7; ++level)
        addBlocks(solids,
                  {{{0.f, 3.071f + 2.017f * (float) level, 0.33f},
                    {width, 0.129f, 0.14f},
                    bronze}});

    for (auto pier = 0; pier <= numSlits; ++pier)
        addBlocks(
            solids,
            {{{((float) pier - (float) numSlits * 0.5f) * slitPitch, 10.05f, 0.17f},
              {slitPitch - slitWidth, 14.6f, 0.546f},
              mist}});
}

// Two storeys of plain windows at both ends of the back.
void addBackCornerWindows(Landmark& landmark)
{
    auto windows = SolidGroup {};

    for (auto side: {-1.f, 1.f})
        for (auto x: {48.67f, 54.718f})
            windows.places.add(alongWall(backFrame(), side * x));

    addBlocks(windows.solids,
              {{{0.f, 10.141f, 0.f}, {3.608f, 6.1f, 0.156f}, glass},
               {{0.f, 24.372f, 0.f}, {3.608f, 6.8f, 0.156f}, glass}});

    for (auto y: {7.f, 13.32f, 20.826f, 27.87f})
        addBlocks(windows.solids,
                  {{{0.f, y, 0.154f}, {4.047f, 0.256f, 0.623f}, chalk}});

    for (auto& place: windows.places)
        for (auto [foot, top]: {std::pair {7.f, 13.3f}, std::pair {20.8f, 27.8f}})
            for (auto x: {-0.6f, 0.6f})
                addWindowBar(
                    landmark, place, {x, foot, 0.12f}, {x, top, 0.12f}, 0.1f);

    landmark.solidGroups.add(std::move(windows));
}

// Small windows under gables, between the tall ones of the back.
void addGabledWindows(Landmark& landmark)
{
    auto windows =
        SolidGroup {.places = evenlySpaced(backFrame(), numBackBays - 1, backPitch),
                    .solids = {}};
    auto& solids = windows.solids;

    addBlocks(solids,
              {{{0.f, 20.118f, 0.169f}, {2.294f, 4.068f, 0.48f}, shadow},
               {{0.f, 20.12f, 0.442f}, {1.773f, 3.938f, 0.12f}, glass},
               {{0.f, 22.143f, 0.496f}, {3.393f, 0.293f, 0.842f}, mist}});

    for (auto side: {-1.f, 1.f})
        addBlocks(solids,
                  {{{0.99f, 20.114f, 0.375f}, {0.292f, 4.085f, 0.441f}, mist}},
                  side);

    solids.add({.shape = gable(
                    {{0.f, 22.28f, 0.496f}, 3.393f, 0.813f}, 0.93f, Ridge::outwards),
                .colour = chalk});

    for (auto& place: windows.places)
        addWindowBar(
            landmark, place, {0.f, 18.1f, 0.52f}, {0.f, 22.1f, 0.52f}, 0.089f);

    landmark.solidGroups.add(std::move(windows));
}

void addBackWall(Landmark& landmark)
{
    auto back = SolidGroup {.places = {backFrame()}, .solids = {}};
    addCourses(back.solids, backLength);

    for (auto y: {2.741f, 17.363f, 32.956f, 33.512f, 34.046f})
        addBlocks(back.solids,
                  {{{0.f, y, 0.161f}, {93.575f, 0.308f, 1.083f}, chalk}});

    addStackWindows(back.solids);
    landmark.solidGroups.add(std::move(back));
}
} // namespace

void addSides(Landmark& landmark)
{
    addUpperWindows(landmark);
    addLowerFlankWindows(landmark);
    addPortals(landmark);
    addFlankCourses(landmark);
    addBackWall(landmark);
    addBackCornerWindows(landmark);
    addGabledWindows(landmark);

    constexpr auto besideFlanks = 59.27f;
    constexpr auto behindTheBack = -44.05f;
    constexpr auto besidePortals = 59.8f;
    constexpr auto halfPortal = 3.31f;

    landmark.streetWalls.add(
        Towers::block(-besideFlanks, behindTheBack, besideFlanks, 38.2f));
    landmark.streetWalls.add(Towers::block(-besidePortals,
                                           flankMiddle - halfPortal,
                                           besidePortals,
                                           flankMiddle + halfPortal));
}
} // namespace blendiny::Landmarks::PublicLibrary
