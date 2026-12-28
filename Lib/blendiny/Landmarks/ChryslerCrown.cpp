#include "ChryslerCrown.h"
#include "SpireCore.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace blendiny::Landmarks
{
namespace ChryslerCrown
{
using eacp::Maths::Vec3;
using Shapes::Frontage;
using Shapes::SrgbColour;
using World::PointXZ;

// The sizes and colours are from districts/chrysler.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto steel = SrgbColour {0xb9, 0xb9, 0xb8};
constexpr auto slate = SrgbColour {0x51, 0x57, 0x5d};
constexpr auto windowGlass = SrgbColour {0x18, 0x26, 0x34};
constexpr auto windowFrame = SrgbColour {0x12, 0x19, 0x1e};
constexpr auto dormerMarble = SrgbColour {0xe5, 0xdf, 0xd2};
constexpr auto mullionStone = SrgbColour {0xb3, 0xae, 0xa6};

constexpr auto crownFoot = 214.7f;
constexpr auto numSides = 4;
constexpr auto numStoreys = 5;
constexpr auto archSteps = 24;

// Blendi's dormers stand 7 cm further out, beyond the tower's walls.
constexpr auto dormerFront = 13.7f;
constexpr auto dormerArch = Arch {6.16f, 241.8f, 6.33f};

struct FanTier
{
    Arch arch;
    int numWindows;

    // Radians from the top to either end of the fan.
    float spread;
};

constexpr auto fanTiers = std::array {FanTier {{10.5f, 248.3f, 11.37f}, 6, 1.36f},
                                      FanTier {{9.45f, 255.5f, 10.82f}, 5, 1.245f},
                                      FanTier {{8.08f, 263.f, 10.23f}, 5, 1.245f},
                                      FanTier {{6.73f, 270.5f, 9.7f}, 5, 1.245f},
                                      FanTier {{5.24f, 278.1f, 9.28f}, 3, 1.11f},
                                      FanTier {{3.74f, 285.8f, 8.89f}, 3, 1.11f},
                                      FanTier {{2.02f, 292.8f, 8.55f}, 2, 1.11f}};

constexpr auto lowestVault = fanTiers.front().arch.halfWidth;

float turnAlongArch(int step)
{
    return eacp::Maths::radians(90.f) * (float) (2 * step - archSteps) / archSteps;
}

// Follows the arch on a front at that distance from the axis.
eacp::Vector<Sweep::Station> pathOver(const Arch& arch, float front)
{
    auto path = eacp::Vector<Sweep::Station> {};

    for (auto step = 0; step <= archSteps; ++step)
    {
        auto turn = turnAlongArch(step);
        auto [across, height] = arch.at(turn);
        auto away =
            Vec3 {std::sin(turn) * arch.rise, std::cos(turn) * arch.halfWidth, 0.f};

        path.add({{across, height, front},
                  eacp::Maths::normalize(away),
                  {0.f, 0.f, 1.f}});
    }

    return path;
}

Slab filledArch(const Arch& arch, float back, float front)
{
    auto slab = Slab {{}, back, front};

    for (auto step = archSteps; step >= 0; --step)
        slab.outline.add(arch.at(turnAlongArch(step)));

    return slab;
}

Slab uprightPlate(
    float middle, float width, float bottom, float top, float back, float front)
{
    auto left = middle - width * 0.5f;
    auto right = middle + width * 0.5f;

    return {
        {{left, bottom}, {right, bottom}, {right, top}, {left, top}}, back, front};
}

struct Fan
{
    struct Window
    {
        Slab::Corner left;
        Slab::Corner right;
        Slab::Corner tip;
    };

    // Its feet are on the arch of the tier below.
    Slab::Corner footAt(float turn) const
    {
        constexpr auto widestShare = 0.78f;

        auto reach = std::min(below.halfWidth, tier.arch.halfWidth * widestShare);
        auto across = reach * std::sin(turn);
        return {across, below.heightAt(across)};
    }

    float windowStep() const { return 2.f * tier.spread / (float) tier.numWindows; }

    float middleOf(int window) const
    {
        return ((float) window + 0.5f) * windowStep() - tier.spread;
    }

    Window windowAt(int index) const
    {
        constexpr auto halfWidthInSteps = 0.34f;
        constexpr auto tipInside = 0.946f;
        constexpr auto tipBelowArch = 0.913f;

        auto middle = middleOf(index);
        auto halfWidth = halfWidthInSteps * windowStep();
        auto tip = tier.arch.at(middle);

        return {footAt(middle - halfWidth),
                footAt(middle + halfWidth),
                {tip.across * tipInside, tip.height - tipBelowArch}};
    }

    // The top of the folded metal between that window and the next.
    Slab::Corner headAt(int window, float share) const
    {
        constexpr auto start = 0.106f;
        constexpr auto width = 0.788f;
        constexpr auto belowArch = 0.262f;

        auto turn = middleOf(window) + windowStep() * (start + share * width);
        auto [across, height] = tier.arch.at(turn);
        return {across, height - belowArch};
    }

    const FanTier& tier;
    const Arch& below;
};

struct Pier
{
    PointXZ place(PointXZ local) const
    {
        return Frame {{}, facing}.toWorld({middle + local.x, local.z});
    }

    static constexpr auto width = 4.3f;
    static constexpr auto depth = 3.21f;
    static constexpr auto front = 13.796f;
    static constexpr auto top = 234.2f;

    // Radians from downtown towards east.
    float facing;

    // Metres to the right of the axis, seen from outside.
    float middle;
};

constexpr auto pierOffset = 2.638f;
constexpr auto quarterTurn = eacp::Maths::radians(90.f);
constexpr auto piers = std::array {Pier {quarterTurn * 0.5f, -pierOffset},
                                   Pier {quarterTurn * 1.5f, pierOffset},
                                   Pier {quarterTurn * 2.5f, -pierOffset},
                                   Pier {quarterTurn * 3.5f, pierOffset}};

Tier brickworkOn(const Tier& tier, float top)
{
    auto brickwork = tier;
    brickwork.bottom = tier.top;
    brickwork.top = top;
    brickwork.firstStorey = tier.firstStorey + tier.storeys;
    brickwork.storeys = numStoreys;
    brickwork.outline.clear();
    brickwork.faces.clear();
    return brickwork;
}

// The four dormers, joined behind the lowest vault, with a narrow light strip on
// either side of each.
Tier dormers(const Tier& tier)
{
    constexpr auto side = dormerArch.halfWidth;
    constexpr auto hidden = lowestVault - 0.1f;
    constexpr auto stripFront = lowestVault + 0.09f;
    constexpr auto stripStart = 7.4f;
    constexpr auto stripEnd = 9.32f;

    struct Edge
    {
        PointXZ from;
        Face face;
    };

    auto blank = Face {Frontage::partyWall};
    auto oneWindow = Face {.strips = {1}};
    auto quarter = eacp::Vector<Edge> {{{-side, dormerFront}, {.strips = {1, 2, 1}}},
                                       {{side, dormerFront}, {}},
                                       {{side, hidden}, blank},
                                       {{stripStart, hidden}, blank},
                                       {{stripStart, stripFront}, oneWindow},
                                       {{stripEnd, stripFront}, blank},
                                       {{stripEnd, hidden}, blank},
                                       {{hidden, hidden}, blank},
                                       {{hidden, stripEnd}, blank},
                                       {{stripFront, stripEnd}, oneWindow},
                                       {{stripFront, stripStart}, blank},
                                       {{hidden, stripStart}, blank},
                                       {{hidden, side}, {}}};

    auto brickwork = brickworkOn(tier, dormerArch.springing());
    brickwork.look.strips = Shapes::StripStyle::ribbedSpandrels;

    for (auto turn = 0; turn < numSides; ++turn)
        for (auto& [from, face]: quarter)
        {
            brickwork.outline.add(from);
            brickwork.faces.add(face);
            from = {from.z, -from.x};
        }

    return brickwork;
}

Tier pierTier(const Tier& tier, const Pier& pier)
{
    constexpr auto half = Pier::width * 0.5f;
    constexpr auto back = Pier::front - Pier::depth;

    auto brickwork = brickworkOn(tier, Pier::top);
    brickwork.outline = {pier.place({-half, Pier::front}),
                         pier.place({half, Pier::front}),
                         pier.place({half, back}),
                         pier.place({-half, back})};

    auto blank = Face {Frontage::partyWall};
    brickwork.faces = {{}, blank, blank, blank};
    return brickwork;
}

struct Builder
{
    void addSteel(auto shape)
    {
        solids.add({.shape = std::move(shape),
                    .colour = steel,
                    .copies = numSides,
                    .isMetal = true});
    }

    void addMatt(Slab slab, SrgbColour colour)
    {
        solids.add({std::move(slab), colour, numSides});
    }

    void addPierCaps()
    {
        constexpr auto width = 4.35f;
        constexpr auto bottom = Pier::top - 0.065f;
        constexpr auto top = 234.385f;
        constexpr auto front = Pier::front + 0.07f;

        for (auto& pier: piers)
            solids.add({.shape = uprightPlate(
                            pier.middle, width, bottom, top, front - 3.34f, front),
                        .colour = steel,
                        .firstTurn = pier.facing,
                        .isMetal = true});
    }

    void addDormerArches()
    {
        constexpr auto thickness = 0.43f;
        constexpr auto insideLowestVault = lowestVault - 0.1f - dormerFront;

        addSteel(Sweep {{{-thickness, insideLowestVault},
                         {-thickness, 0.065f},
                         {0.04f, 0.065f},
                         {0.04f, insideLowestVault}},
                        pathOver(dormerArch, dormerFront)});

        constexpr auto intoTheRim = 0.2f;
        auto gable = dormerArch;
        gable.halfWidth -= intoTheRim;
        gable.top -= intoTheRim;
        gable.rise -= intoTheRim;
        addMatt(filledArch(gable, dormerFront - 0.3f, dormerFront), dormerMarble);
    }

    void addDormerFronts()
    {
        constexpr auto springing = dormerArch.springing();
        constexpr auto behindTheWall = dormerFront - 0.1f;
        constexpr auto archedWindowRise = 1.79f;

        auto archedWindow =
            Arch {1.5f, springing + archedWindowRise, archedWindowRise};
        addMatt(filledArch(archedWindow, behindTheWall, dormerFront + 0.032f),
                windowGlass);
        addMatt(uprightPlate(0.f,
                             0.175f,
                             crownFoot,
                             archedWindow.top,
                             behindTheWall,
                             dormerFront + 0.142f),
                mullionStone);

        for (auto side: {-1.f, 1.f})
        {
            constexpr auto sashMiddle = dormerArch.top - 3.28f;
            constexpr auto halfSash = 0.615f;

            addMatt(uprightPlate(side * 1.58f,
                                 0.98f,
                                 sashMiddle - halfSash,
                                 sashMiddle + halfSash,
                                 behindTheWall,
                                 dormerFront + 0.09f),
                    windowGlass);
            addMatt(uprightPlate(side * 1.79f,
                                 0.19f,
                                 crownFoot,
                                 springing,
                                 behindTheWall,
                                 dormerFront + 0.17f),
                    mullionStone);
            addSteel(uprightPlate(side * 6.f,
                                  0.36f,
                                  crownFoot,
                                  springing,
                                  behindTheWall,
                                  dormerFront + 0.18f));
        }
    }

    void addVault(const Arch& arch, float foot)
    {
        solids.add({.shape = CrossVault {arch, foot, archSteps},
                    .colour = steel,
                    .isMetal = true});

        addSteel(Sweep {
            {{-0.22f, -0.05f}, {-0.22f, 0.065f}, {0.04f, 0.065f}, {0.04f, -0.05f}},
            pathOver(arch, arch.halfWidth)});
    }

    void addWindow(const Fan& fan, int index)
    {
        constexpr auto feetBelowArch = 0.07f;
        constexpr auto halfFrame = 0.078f;
        constexpr auto halfBar = 0.033f;

        auto wall = fan.tier.arch.halfWidth;
        auto back = wall - 0.05f;
        auto [left, right, tip] = fan.windowAt(index);

        addMatt({{{left.across, left.height - feetBelowArch},
                  {right.across, right.height - feetBelowArch},
                  tip},
                 back,
                 wall + 0.035f},
                windowGlass);

        for (auto& foot: {left, right})
        {
            addMatt(strip(foot, tip, halfFrame, back, wall + 0.045f), windowFrame);
            addSteel(strip(foot, tip, halfBar, back, wall + 0.075f));
        }
    }

    static Slab strip(const Slab::Corner& low,
                      const Slab::Corner& high,
                      float halfWidth,
                      float back,
                      float front)
    {
        auto across = high.across - low.across;
        auto up = high.height - low.height;
        auto length = std::hypot(across, up);
        auto x = up / length * halfWidth;
        auto y = -across / length * halfWidth;

        return {{{low.across - x, low.height - y},
                 {low.across + x, low.height + y},
                 {high.across + x, high.height + y},
                 {high.across - x, high.height - y}},
                back,
                front};
    }

    // Splayed metal between two windows, whose folds widen upwards.
    void addFolds(const Fan& fan, int window)
    {
        constexpr auto numFolds = 6;
        constexpr auto halfWidth = 0.5f;
        constexpr auto ridge = 0.1f;

        auto start = fan.windowAt(window).right;
        auto end = fan.windowAt(window + 1).left;

        auto footAt = [&](float share)
        {
            return Slab::Corner {std::lerp(start.across, end.across, share),
                                 std::lerp(start.height, end.height, share)};
        };

        for (auto fold = 0; fold < numFolds; ++fold)
        {
            auto shareAt = [&](float place)
            { return ((float) fold + place) / (float) numFolds; };

            auto low = footAt(shareAt(0.5f));
            auto high = fan.headAt(window, shareAt(0.5f));
            auto along = eacp::Maths::normalize(
                Vec3 {high.across - low.across, high.height - low.height, 0.f});
            auto aside = Vec3 {-along.y, along.x, 0.f};

            auto widthOf = [&](const Slab::Corner& left, const Slab::Corner& right)
            {
                return std::abs((right.across - left.across) * aside.x
                                + (right.height - left.height) * aside.y);
            };

            auto stationAt = [&](const Slab::Corner& middle, float width)
            {
                return Sweep::Station {
                    {middle.across, middle.height, fan.tier.arch.halfWidth},
                    aside,
                    {0.f, 0.f, 1.f},
                    width};
            };

            auto lowWidth = widthOf(footAt(shareAt(0.f)), footAt(shareAt(1.f)));
            auto highWidth = widthOf(fan.headAt(window, shareAt(0.f)),
                                     fan.headAt(window, shareAt(1.f)));

            addSteel(Sweep {{{-halfWidth, 0.f}, {0.f, ridge}, {halfWidth, 0.f}},
                            {stationAt(low, lowWidth), stationAt(high, highWidth)}});
        }
    }

    void addVaults()
    {
        constexpr auto footBelowSpringing = 1.5f;

        auto below = dormerArch;
        auto foot = crownFoot;

        for (auto& tier: fanTiers)
        {
            auto fan = Fan {tier, below};
            addVault(tier.arch, foot);

            for (auto window = 0; window < tier.numWindows; ++window)
            {
                addWindow(fan, window);

                if (window + 1 < tier.numWindows)
                    addFolds(fan, window);
            }

            below = tier.arch;
            foot = below.springing() - footBelowSpringing;
        }
    }

    void addNeedle(eacp::Vector<ThinBar>& thinBars)
    {
        constexpr auto profile = std::array {Lathe::Ring {288.f, 1.66f},
                                             Lathe::Ring {292.1f, 1.44f},
                                             Lathe::Ring {294.4f, 0.88f},
                                             Lathe::Ring {298.2f, 0.62f},
                                             Lathe::Ring {311.4f, 0.21f},
                                             Lathe::Ring {318.9f, 0.04f}};
        constexpr auto numRibs = 8;
        constexpr auto numRibbed = (int) profile.size() - 1;
        constexpr auto firstSlenderRing = 2;

        addSpireCore(thinBars, std::span {profile}.subspan(firstSlenderRing), steel);

        auto needle = Lathe {{}, 20};

        for (auto& ring: profile)
            needle.profile.add(ring);

        solids.add({.shape = std::move(needle), .colour = steel, .isMetal = true});

        for (auto index = 1; index < numRibbed; ++index)
        {
            constexpr auto collarReach = 0.08f;
            constexpr auto collarHeight = 0.14f;

            auto& [lowHeight, lowRadius] = profile[index - 1];
            auto& [height, radius] = profile[index];
            auto collar = radius + collarReach;

            solids.add({.shape = Beam {{0.f, lowHeight, lowRadius},
                                       {0.f, height, radius},
                                       0.066f},
                        .colour = steel,
                        .copies = numRibs,
                        .isMetal = true});
            solids.add(
                {Lathe {{{height, collar}, {height + collarHeight, collar}}, 16},
                 slate});
        }
    }

    eacp::Vector<Solid>& solids;
};
} // namespace ChryslerCrown

void addChryslerCrown(Landmark& landmark)
{
    auto roof = landmark.tiers.back();
    landmark.tiers.add(ChryslerCrown::dormers(roof));

    for (auto& pier: ChryslerCrown::piers)
        landmark.tiers.add(ChryslerCrown::pierTier(roof, pier));

    auto builder = ChryslerCrown::Builder {landmark.solids};
    builder.addPierCaps();
    builder.addDormerArches();
    builder.addDormerFronts();
    builder.addVaults();
    builder.addNeedle(landmark.thinBars);
}
} // namespace blendiny::Landmarks
