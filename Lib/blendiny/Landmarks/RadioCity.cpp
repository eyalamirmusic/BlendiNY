#include "LandmarkEntries.h"
#include "SignLetters.h"
#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <array>
#include <cmath>
#include <tuple>
#include <utility>

namespace blendiny::Landmarks
{
// The sizes and colours are from districts/rockefeller.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace RadioCity
{
namespace
{
using eacp::Maths::halfPi;
using eacp::Maths::Vec3;
using Shapes::SrgbColour;
using World::PointXZ;

constexpr auto limestone = SrgbColour {0xc8, 0xbc, 0xa8};
constexpr auto agedLimestone = SrgbColour {0xb0, 0xa3, 0x8f};
constexpr auto granite = SrgbColour {0x5c, 0x57, 0x53};
constexpr auto brick = SrgbColour {0x30, 0x33, 0x3b};
constexpr auto glass = SrgbColour {0x35, 0x41, 0x4b};
constexpr auto doorSteel = SrgbColour {0x35, 0x3d, 0x41};
constexpr auto bronze = SrgbColour {0x7a, 0x5c, 0x3b};
constexpr auto roofGrey = SrgbColour {0x8d, 0x88, 0x80};
constexpr auto roofLawn = SrgbColour {0x4b, 0x5b, 0x36};

constexpr auto signSteel = SrgbColour {0xc5, 0xc6, 0xc8};
constexpr auto capSteel = SrgbColour {0xa4, 0xa9, 0xaf};
constexpr auto canopyDark = SrgbColour {0x31, 0x2e, 0x31};
constexpr auto canopyLight = SrgbColour {0xff, 0xd9, 0x88};
constexpr auto neonRed = SrgbColour {0xcc, 0x29, 0x23};
constexpr auto neonBlue = SrgbColour {0x4c, 0x55, 0xff};
constexpr auto neonBacking = SrgbColour {0x2c, 0x32, 0x6f};
constexpr auto gold = SrgbColour {0xff, 0xe4, 0x6d};
constexpr auto goldBacking = SrgbColour {0x18, 0x13, 0x09};
constexpr auto tickerCream = SrgbColour {0xff, 0xff, 0xcc};

constexpr auto facingStreet = 0.f;
constexpr auto facingEast = halfPi;
constexpr auto facingUptown = eacp::Maths::pi;
constexpr auto facingAvenue = -halfPi;

// A local point of Rockefeller Center.
Frame onSite(PointXZ point)
{
    constexpr auto site = Frame {.centre = {-555.18f, -4404.68f}, .turn = 0.06275f};
    return {.centre = site.toWorld(point), .turn = site.turn};
}

Solid part(SrgbColour colour, const Vec3& middle, const Vec3& size)
{
    return {.shape = box(middle, size), .colour = colour};
}

// The hall: a plain stone box with a lower roof round it, between the tower on the
// avenue and its neighbour.
constexpr auto hallWidth = 70.47f;
constexpr auto hallDepth = 60.96f;
constexpr auto sideRoof = 31.96f;
constexpr auto hallRoof = 35.13f;
constexpr auto wallFace = hallDepth * 0.5f;

Tier stoneTier(float bottom, float top, float depth)
{
    auto tier = Tier {.bottom = bottom,
                      .top = top,
                      .outline = Towers::centredBlock({}, hallWidth, depth)};
    tier.faces.resize(tier.outline.size());
    tier.roofColour = roofGrey;
    Towers::makeBlank(tier, limestone);
    return tier;
}

// On a wall of the hall, seen from outside.
struct WallArea
{
    float across = 0.f;
    float bottom = 0.f;
    float width = 0.f;
    float height = 0.f;
};

Solid onWall(SrgbColour colour, const WallArea& area, float proud)
{
    return part(colour,
                {area.across, area.bottom + area.height * 0.5f, wallFace},
                {area.width, area.height, 2.f * proud});
}

// Panes between upright stone bars, with a sill at every storey.
void addWindows(eacp::Vector<Solid>& solids,
                const WallArea& area,
                int numBays,
                int numStoreys)
{
    solids.add(onWall(glass, area, 0.05f));

    for (auto bar = 0; bar <= numBays; ++bar)
    {
        auto isStrong = bar % 4 == 1;
        auto across =
            area.across + area.width * ((float) bar / (float) numBays - 0.5f);
        solids.add(
            onWall(limestone,
                   {across, area.bottom, isStrong ? 0.41f : 0.28f, area.height},
                   isStrong ? 0.32f : 0.24f));
    }

    for (auto sill = 0; sill <= numStoreys; ++sill)
    {
        constexpr auto height = 0.7f;
        auto middle = area.bottom + area.height * (float) sill / (float) numStoreys;
        solids.add(
            onWall(agedLimestone,
                   {area.across, middle - height * 0.5f, area.width + 0.36f, height},
                   0.16f));
    }
}

// Tall panels of dark brick, each below a window.
void addFlutes(eacp::Vector<Solid>& solids, const WallArea& area)
{
    constexpr auto count = 5;
    constexpr auto widthShare = 0.529f;
    constexpr auto windowBelowTop = 4.1f;
    constexpr auto windowHeight = 2.144f;

    for (auto index = 0; index < count; ++index)
    {
        auto spacing = area.width / (float) count;
        auto across = area.across + spacing * ((float) index - 2.f);
        auto width = spacing * widthShare;
        solids.add(onWall(brick, {across, area.bottom, width, area.height}, 0.15f));
        solids.add(onWall(glass,
                          {across,
                           area.bottom + area.height - windowBelowTop,
                           width - 0.2f,
                           windowHeight},
                          0.2f));
    }
}

void addBaseAndCornice(eacp::Vector<Solid>& solids)
{
    constexpr auto belowGround = -0.6f;
    constexpr auto baseTop = 4.75f;

    solids.add(onWall(
        granite, {0.f, belowGround, hallWidth, baseTop - belowGround}, 0.12f));
    solids.add(onWall(agedLimestone, {0.f, 31.6f, hallWidth, 0.4f}, 0.3f));
}

SolidGroup aroundOrigin(float turn, eacp::Vector<Solid> solids)
{
    return {.places = {Frame {.centre = {}, .turn = turn}},
            .solids = std::move(solids)};
}

SolidGroup streetFront()
{
    auto solids = eacp::Vector<Solid> {};
    addBaseAndCornice(solids);
    addWindows(solids, {19.7f, 7.3f, 29.47f, 20.2f}, 11, 6);
    addFlutes(solids, {-7.99f, 7.32f, 24.52f, 18.96f});

    for (auto across: {-22.4f, -18.75f, 7.2f, 16.19f, 23.01f, 30.82f})
    {
        solids.add(onWall(bronze, {across, -0.3f, 2.88f, 3.15f}, 0.18f));

        for (auto side: {-1.f, 1.f})
            solids.add(
                onWall(glass, {across + side * 0.65f, 0.1f, 1.1f, 2.35f}, 0.22f));
    }

    return aroundOrigin(facingStreet, std::move(solids));
}

SolidGroup uptownFront()
{
    constexpr auto numDoors = 6;

    auto solids = eacp::Vector<Solid> {};
    addBaseAndCornice(solids);
    addWindows(solids, {6.07f, 20.95f, 57.9f, 6.2f}, 19, 2);
    addWindows(solids, {-29.f, 5.4f, 11.2f, 22.3f}, 4, 6);
    addFlutes(solids, {21.99f, 6.6f, 23.12f, 13.6f});

    for (auto door = 0; door < numDoors; ++door)
    {
        auto across = -27.17f + 11.382f * (float) door;
        solids.add(onWall(doorSteel, {across, -0.3f, 4.04f, 4.7f}, 0.18f));
        solids.add(
            part(bronze, {across, 4.64f, wallFace + 0.7f}, {4.92f, 0.16f, 1.5f}));
    }

    return aroundOrigin(facingUptown, std::move(solids));
}

Landmark musicHall()
{
    constexpr auto clerestoryDepth = 49.49f;

    auto landmark = Landmark {};
    landmark.name = "Radio City Music Hall";
    landmark.bins = {1083862};
    landmark.frame = onSite({-93.085f, -85.01f});
    landmark.tiers = {stoneTier(0.f, sideRoof, hallDepth),
                      stoneTier(sideRoof, hallRoof, clerestoryDepth)};
    landmark.streetWalls = {landmark.tiers.front().outline};
    landmark.solids.add(
        part(roofLawn, {0.f, 35.3f, 0.f}, {64.21f, 0.9f, clerestoryDepth - 1.f}));
    landmark.solidGroups = {streetFront(), uptownFront()};
    return landmark;
}

// The signs' origin is the corner of Sixth Avenue and 50th Street, just inside both
// walls. Their x is east along the street, and z towards it.
constexpr auto reach = 3.6f;
constexpr auto canopyBottom = 3.78f;
constexpr auto canopyTop = 7.02f;
constexpr auto avenueLength = 18.f;
constexpr auto cornerPanelLength = 14.11f;

constexpr auto lettersMiddle = 5.8f;
constexpr auto letterDepth = 0.12f;
constexpr auto intoTheSign = 0.03f;

using Path = eacp::Vector<Sweep::Station>;

Sweep::Station stationAt(float x, float z, float turn)
{
    return {.at = {x, 0.f, z},
            .upwards = {0.f, 1.f, 0.f},
            .outwards = {std::sin(turn), 0.f, std::cos(turn)}};
}

Path straightPath(float west, float east)
{
    return {stationAt(west, 0.f, facingStreet), stationAt(east, 0.f, facingStreet)};
}

Path pathRoundTheCorner()
{
    constexpr auto cornerSteps = 12;

    auto path = Path {stationAt(0.f, -avenueLength, facingAvenue)};

    for (auto step = 0; step <= cornerSteps; ++step)
        path.add(stationAt(
            0.f, 0.f, facingAvenue * (1.f - (float) step / (float) cornerSteps)));

    path.add(stationAt(cornerPanelLength, 0.f, facingStreet));
    return path;
}

struct Band
{
    float bottom = 0.f;
    float top = 0.f;
    float back = 0.f;
    float front = 0.f;
};

Solid bandAlong(const Path& path, const Band& band, SrgbColour colour)
{
    auto [bottom, top, back, front] = band;

    return {.shape = Sweep {.section = {{.upwards = bottom, .outwards = back},
                                        {.upwards = bottom, .outwards = front},
                                        {.upwards = top, .outwards = front},
                                        {.upwards = top, .outwards = back}},
                            .path = path},
            .colour = colour};
}

void addCanopy(eacp::Vector<Solid>& solids, const Path& path)
{
    constexpr auto lightRows = 4;

    solids.add(bandAlong(path, {canopyBottom, canopyTop, 0.f, reach}, signSteel));
    solids.add(bandAlong(
        path, {canopyBottom - 0.08f, canopyBottom, 0.f, reach - 0.03f}, canopyDark));

    for (auto row = 0; row < lightRows; ++row)
    {
        auto back = 0.2f + 0.84f * (float) row;
        solids.add(bandAlong(
            path,
            {canopyBottom - 0.12f, canopyBottom - 0.06f, back, back + 0.58f},
            canopyLight));
    }

    for (auto height: {3.86f, 4.8f, 6.89f})
    {
        constexpr auto inside = reach - 0.05f;
        solids.add(bandAlong(path,
                             {height - 0.1f, height + 0.1f, inside, reach + 0.04f},
                             neonBacking));
        solids.add(bandAlong(path,
                             {height - 0.05f, height + 0.05f, inside, reach + 0.08f},
                             neonBlue));
    }
}

Solid ticker(float across, float width, float bendRadius)
{
    constexpr auto proud = 0.1f;

    return {
        .shape =
            Screen {.picture = {.pattern = Shapes::ScreenPattern::ticker,
                                .colours = {canopyDark, tickerCream, tickerCream}},
                    .middle = {across, 4.33f, reach + proud},
                    .width = width - 2.f * screenRim,
                    .height = 0.42f,
                    .depth = 0.35f,
                    .bendRadius = bendRadius},
        .colour = canopyDark};
}

void addName(eacp::Vector<Solid>& solids,
             std::string_view text,
             float across,
             float pitch)
{
    addSignText(solids,
                {.text = text,
                 .middle = {across, lettersMiddle, reach - intoTheSign},
                 .pitch = pitch,
                 .height = 1.35f,
                 .stroke = 0.23f,
                 .depth = letterDepth + intoTheSign,
                 .colour = neonRed});
}

void addGoldText(eacp::Vector<Solid>& solids,
                 std::string_view text,
                 const Vec3& middle,
                 float pitch)
{
    addSignText(solids,
                {.text = text,
                 .middle = middle,
                 .pitch = pitch,
                 .height = pitch * 1.55f,
                 .stroke = pitch * 0.19f,
                 .depth = 0.07f,
                 .colour = gold});
}

void addMusicHall(eacp::Vector<Solid>& solids, float across, float width)
{
    constexpr auto pitches = 10.4f;
    constexpr auto front = reach + 0.06f;

    solids.add(part(goldBacking,
                    {across, lettersMiddle, reach},
                    {width, 1.4f, 2.f * (front - reach)}));
    addGoldText(solids,
                "MUSIC HALL",
                {across, lettersMiddle, front - intoTheSign},
                width / pitches);
}

SolidGroup avenueSigns()
{
    constexpr auto middle = -avenueLength * 0.5f;

    auto solids = eacp::Vector<Solid> {};
    addMusicHall(solids, middle - 5.9f, 5.6f);
    addName(solids, "RADIO CITY", middle + 2.95f, 1.2f);
    solids.add(ticker(middle, avenueLength - 0.1f, 0.f));
    return aroundOrigin(facingAvenue, std::move(solids));
}

SolidGroup cornerTicker()
{
    constexpr auto radius = reach + 0.1f;
    constexpr auto length = radius * halfPi - 0.1f;

    return aroundOrigin(facingAvenue * 0.5f, {ticker(0.f, length, radius)});
}

// Flat letters, each turned a little further round the corner.
void addCornerName(eacp::Vector<SolidGroup>& groups)
{
    constexpr auto radius = reach + 0.06f;

    auto path = pathRoundTheCorner();
    auto arc = Path {};

    for (auto& station: path)
        if (station.at.x == 0.f && station.at.z == 0.f)
            arc.add(station);

    groups.add(aroundOrigin(
        facingStreet,
        {bandAlong(
            arc,
            {lettersMiddle - 0.7f, lettersMiddle + 0.7f, reach - 0.1f, radius},
            goldBacking)}));

    constexpr auto text = std::string_view {"MUSIC HALL"};
    constexpr auto turnPerLetter = 0.143f;

    for (auto index = 0; index < (int) text.size(); ++index)
    {
        auto turn =
            facingAvenue * 0.5f
            + turnPerLetter * ((float) index - (float) (text.size() - 1) * 0.5f);
        auto solids = eacp::Vector<Solid> {};
        addGoldText(solids,
                    text.substr((std::size_t) index, 1),
                    {0.f, lettersMiddle, radius - intoTheSign},
                    0.53f);

        if (!solids.empty())
            groups.add(aroundOrigin(turn, std::move(solids)));
    }
}

// On an end of the marquee, above the sidewalk. Its solids stand around the end's
// middle.
SolidGroup marqueeEnd(PointXZ centre, float turn)
{
    auto solids = eacp::Vector<Solid> {};

    for (auto& [text, height, pitch]:
         {std::tuple {std::string_view {"RADIO"}, 6.22f, 0.64f},
          std::tuple {std::string_view {"CITY"}, 5.25f, 0.68f}})
        addSignText(solids,
                    {.text = text,
                     .middle = {0.f, height, -intoTheSign},
                     .pitch = pitch,
                     .height = 0.76f,
                     .stroke = 0.13f,
                     .depth = letterDepth,
                     .colour = neonRed});

    return {.places = {Frame {.centre = centre, .turn = turn}},
            .solids = std::move(solids)};
}

SolidGroup streetSigns()
{
    struct Panel
    {
        float middle() const { return (west + east) * 0.5f; }

        float west = 0.f;
        float east = 0.f;
    };

    constexpr auto panels = std::array {Panel {0.f, cornerPanelLength},
                                        Panel {15.249f, 28.24f},
                                        Panel {29.321f, 43.1f},
                                        Panel {44.254f, 57.787f}};

    auto solids = eacp::Vector<Solid> {};
    addCanopy(solids, pathRoundTheCorner());

    for (auto& panel: panels)
    {
        if (panel.west > 0.f)
            addCanopy(solids, straightPath(panel.west, panel.east));

        solids.add(ticker(panel.middle(), panel.east - panel.west - 0.1f, 0.f));
    }

    addName(solids, "RADIO CITY", panels[0].middle(), 1.32f);
    addName(solids, "RADIO", panels[1].middle(), 1.67f);
    addName(solids, "CITY", panels[2].middle() - 3.5f, 1.4f);
    addMusicHall(solids, panels[2].middle() + 3.5f, 5.9f);
    addName(solids, "RADIO CITY", panels[3].middle(), 1.27f);
    return aroundOrigin(facingStreet, std::move(solids));
}

// The two upright signs over the avenue.
constexpr auto bladeMiddles = std::array {-16.754f, -1.128f};
constexpr auto bladeWidth = 0.966f;
constexpr auto bladeFoot = canopyTop - 0.1f;
constexpr auto bladeTop = 34.7f;
constexpr auto bladeFront = 2.8f;
constexpr auto bladeSideMiddle = 1.49f;

SolidGroup blades()
{
    constexpr auto noseRadius = bladeWidth * 0.5f;
    constexpr auto noseSteps = 8;

    auto group = SolidGroup {};

    for (auto middle: bladeMiddles)
        group.places.add(Frame {.centre = {0.f, middle}, .turn = facingAvenue});

    auto plan = World::Ring {{-noseRadius, 0.f}, {noseRadius, 0.f}};

    for (auto step = 0; step <= noseSteps; ++step)
    {
        auto turn = eacp::Maths::pi * (float) step / (float) noseSteps;
        plan.add(
            {std::cos(turn) * noseRadius, bladeFront + std::sin(turn) * noseRadius});
    }

    plan = Towers::wound(std::move(plan));
    group.solids.add({.shape = Frustum {.bottom = bladeFoot,
                                        .top = bladeTop,
                                        .lower = plan,
                                        .upper = plan},
                      .colour = signSteel});
    group.solids.add(part(capSteel, {0.f, bladeTop, 1.6f}, {1.39f, 0.24f, 3.6f}));
    return group;
}

// Of both sides of both blades. Its solids stand around the middle of a side, and
// reach out from the blade's middle.
SolidGroup bladeSides()
{
    constexpr auto side = bladeWidth * 0.5f;
    constexpr auto letterPitch = 2.051f;
    constexpr auto firstLetter = 32.737f;
    constexpr auto gapBetweenWords = 1.317f;
    constexpr auto numLettersOfRadio = 5;
    constexpr auto name = std::string_view {"RADIOCITY"};

    auto group = SolidGroup {};

    for (auto middle: bladeMiddles)
        for (auto turn: {facingStreet, facingUptown})
            group.places.add(
                Frame {.centre = {-bladeSideMiddle, middle}, .turn = turn});

    for (auto index = 0; index < (int) name.size(); ++index)
        addSignText(
            group.solids,
            {.text = name.substr((std::size_t) index, 1),
             .middle = {0.f,
                        firstLetter - letterPitch * (float) index
                            - (index >= numLettersOfRadio ? gapBetweenWords : 0.f),
                        side - intoTheSign},
             .pitch = 1.62f,
             .height = 1.72f,
             .stroke = 0.32f,
             .depth = letterDepth + intoTheSign,
             .colour = neonRed});

    constexpr auto musicHallMiddle = 12.3f;
    constexpr auto backingFront = side + 0.05f;
    group.solids.add(part(goldBacking,
                          {0.f, musicHallMiddle, side},
                          {1.8f, 1.6f, 2.f * (backingFront - side)}));

    addGoldText(group.solids,
                "MUSIC",
                {0.f, musicHallMiddle + 0.36f, backingFront - intoTheSign},
                0.34f);
    addGoldText(group.solids,
                "HALL",
                {0.f, musicHallMiddle - 0.36f, backingFront - intoTheSign},
                0.38f);

    for (auto edge: {-1.f, 1.f})
    {
        constexpr auto middleHeight = (bladeFoot + bladeTop) * 0.5f;
        constexpr auto height = bladeTop - bladeFoot - 0.3f;
        group.solids.add(part(
            neonBacking, {edge * 1.13f, middleHeight, side}, {0.3f, height, 0.1f}));
        group.solids.add(part(neonBlue,
                              {edge * 1.13f, middleHeight, side},
                              {0.12f, height - 0.1f, 0.2f}));
    }

    return group;
}

Landmark signs()
{
    auto landmark = Landmark {};
    landmark.name = "Radio City Music Hall's signs";
    landmark.bins = {1083861};
    landmark.keepsBuilding = true;
    landmark.frame = onSite({-166.14f, -54.56f});
    landmark.solidGroups = {streetSigns(),
                            avenueSigns(),
                            cornerTicker(),
                            blades(),
                            bladeSides(),
                            marqueeEnd({-reach * 0.5f, -avenueLength}, facingUptown),
                            marqueeEnd({57.787f, reach * 0.5f}, facingEast)};
    addCornerName(landmark.solidGroups);
    return landmark;
}
} // namespace
} // namespace RadioCity

eacp::Vector<Landmark> radioCity()
{
    return {RadioCity::musicHall(), RadioCity::signs()};
}
} // namespace blendiny::Landmarks
