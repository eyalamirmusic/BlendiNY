#include "ChryslerEagles.h"

#include <eacp/Core/Maths/Constants.h>
#include <eacp/Core/Maths/Quat.h>

#include <array>
#include <cmath>
#include <utility>

namespace blendiny::Landmarks
{
namespace ChryslerEagles
{
using eacp::Maths::Quat;
using eacp::Maths::Vec3;
using Shapes::SrgbColour;
using World::PointXZ;

// The sizes and colours are from districts/chrysler.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto silver = SrgbColour {0xb9, 0xb9, 0xb8};
constexpr auto graphite = SrgbColour {0x32, 0x35, 0x39};
constexpr auto slate = SrgbColour {0x51, 0x57, 0x5d};
constexpr auto hollow = SrgbColour {0x12, 0x19, 0x1e};

constexpr auto acrossAxis = Vec3 {1.f, 0.f, 0.f};
constexpr auto upAxis = Vec3 {0.f, 1.f, 0.f};
constexpr auto forwardAxis = Vec3 {0.f, 0.f, 1.f};

constexpr auto eighthTurn = eacp::Maths::radians(45.f);
constexpr auto bothSides = std::array {-1.f, 1.f};

// Yaw first, then pitch, then roll, each around the turned axes.
Quat turnedBy(float yaw, float pitch, float roll)
{
    return Quat::fromAxisAngle(upAxis, yaw) * Quat::fromAxisAngle(acrossAxis, pitch)
           * Quat::fromAxisAngle(forwardAxis, roll);
}

float turnOfStep(int step, int steps)
{
    return eacp::Maths::radians(360.f * (float) step / (float) steps);
}

// A circle at an exponent of 1, and squarer below it.
struct Fold
{
    static float bent(float value, float exponent)
    {
        return std::copysign(std::pow(std::abs(value), exponent), value);
    }

    // Counter-clockwise from the bottom, with the eagle's beak towards the viewer.
    Slab::Corner at(float turn) const
    {
        return {halfWidth * bent(std::sin(turn), exponent),
                -halfHeight * bent(std::cos(turn), exponent)};
    }

    float halfWidth;
    float halfHeight;
    float exponent;
};

// The outline of a pressed part, seen from its side.
struct Rib
{
    static constexpr Rib upright(float forwards, float middle, float halfHeight)
    {
        return {forwards, middle + halfHeight, forwards, middle - halfHeight};
    }

    float topForwards;
    float top;
    float bottomForwards;
    float bottom;
};

// Its origin is on a corner or a parapet, and it looks towards +z.
struct Ornament
{
    Ornament(eacp::Vector<Solid>& solidsToUse,
             PointXZ place,
             float height,
             float turnToUse)
        : solids(solidsToUse)
        , turn(turnToUse)
    {
        auto [x, z] = Frame {{}, -turn}.toWorld(place);
        origin = {x, height, z};
    }

    void add(auto shape, SrgbColour colour)
    {
        constexpr auto onOppositeSides = 2;

        solids.add({.shape = std::move(shape),
                    .colour = colour,
                    .copies = onOppositeSides,
                    .firstTurn = turn,
                    .isMetal = colour == silver});
    }

    // Carries a fold of height 2 along the ribs.
    void addPress(const Fold& fold,
                  std::initializer_list<Rib> ribs,
                  SrgbColour colour = silver)
    {
        constexpr auto steps = 12;
        auto sweep = Sweep {};

        for (auto step = 0; step < steps; ++step)
        {
            auto [across, height] = fold.at(turnOfStep(step, steps));
            sweep.section.add({height, across});
        }

        for (auto& rib: ribs)
        {
            auto low = Vec3 {0.f, rib.bottom, rib.bottomForwards};
            auto high = Vec3 {0.f, rib.top, rib.topForwards};
            sweep.path.add({origin + (low + high) * 0.5f,
                            eacp::Maths::normalize(high - low),
                            -acrossAxis,
                            eacp::Maths::length(high - low) * 0.5f});
        }

        add(std::move(sweep), colour);
    }

    // The outline is counter-clockwise seen from where the rotated +z points.
    void addPrism(const eacp::Vector<Slab::Corner>& outline,
                  const Vec3& middle,
                  const Quat& rotation,
                  float depth,
                  SrgbColour colour)
    {
        auto across = rotation * acrossAxis;
        auto up = rotation * upAxis;
        auto toFront = rotation * forwardAxis * (depth * 0.5f);
        auto sweep = Sweep {};

        for (auto& corner: outline)
            sweep.section.add({corner.height, corner.across});

        sweep.path = {{origin + middle + toFront, up, across},
                      {origin + middle - toFront, up, across}};
        add(std::move(sweep), colour);
    }

    // Its size is the width, the height and the depth.
    void addBox(const Vec3& middle,
                const Vec3& size,
                const Quat& rotation,
                SrgbColour colour)
    {
        auto x = size.x * 0.5f;
        auto y = size.y * 0.5f;
        addPrism(
            {{-x, -y}, {x, -y}, {x, y}, {-x, y}}, middle, rotation, size.z, colour);
    }

    eacp::Vector<Solid>& solids;
    float turn;

    // As in a solid's shape.
    Vec3 origin;
};

void addHead(Ornament& eagle)
{
    eagle.addPress({1.1f, 1.f, 0.553f},
                   {{-1.56f, 1.02f, -1.56f, -0.37f},
                    {-0.5f, 1.08f, -0.5f, -0.52f},
                    {0.1f, 1.06f, 0.25f, -0.58f},
                    {0.7f, 0.98f, 1.f, -0.2f},
                    {1.25f, 0.93f, 1.5f, 0.12f},
                    {1.9f, 0.89f, 2.f, 0.29f}});

    auto brow = Fold {2.5f, 1.f, 0.571f};
    eagle.addPress(brow,
                   {Rib::upright(0.03f, 0.78f, 0.31f),
                    Rib::upright(0.545f, 0.8f, 0.3f),
                    Rib::upright(1.333f, 0.93f, 0.245f),
                    Rib::upright(1.845f, 0.96f, 0.205f),
                    Rib::upright(2.1f, 0.96f, 0.18f)});

    auto upperBill = Fold {1.6f, 1.f, 0.829f};
    eagle.addPress(upperBill,
                   {{1.79f, 0.973f, 1.79f, 0.393f},
                    {2.073f, 1.014f, 2.027f, 0.346f},
                    {2.379f, 0.934f, 2.181f, 0.326f},
                    {2.636f, 0.743f, 2.284f, 0.277f},
                    {2.786f, 0.5f, 2.374f, 0.2f},
                    {2.845f, 0.239f, 2.455f, 0.081f},
                    {2.838f, -0.022f, 2.522f, -0.078f}});

    auto mouth = Fold {6.f, 1.f, 0.611f};
    eagle.addPress(mouth,
                   {Rib::upright(1.43f, 0.307f, 0.065f),
                    Rib::upright(1.923f, 0.364f, 0.075f),
                    Rib::upright(2.274f, 0.361f, 0.078f),
                    Rib::upright(2.5f, 0.31f, 0.063f)},
                   hollow);

    auto lowerJaw = Fold {3.5f, 1.f, 0.669f};
    eagle.addPress(lowerJaw,
                   {Rib::upright(1.12f, 0.241f, 0.137f),
                    Rib::upright(1.736f, 0.223f, 0.12f),
                    Rib::upright(2.071f, 0.245f, 0.113f),
                    Rib::upright(2.44f, 0.238f, 0.09f)});
}

// A rounded ridge around the shoulders.
Sweep collarRing(const Vec3& middle, const Fold& fold)
{
    constexpr auto steps = 16;
    constexpr auto reach = 0.15f;

    auto ring = Sweep {
        {{-0.118f, 0.f}, {-0.06f, reach}, {0.06f, reach}, {0.118f, 0.f}}, {}, true};

    for (auto step = 0; step < steps; ++step)
    {
        auto [across, height] = fold.at(turnOfStep(step, steps));
        auto before = fold.at(turnOfStep(step - 1, steps));
        auto after = fold.at(turnOfStep(step + 1, steps));
        auto outwards = eacp::Maths::normalize(
            Vec3 {after.height - before.height, before.across - after.across, 0.f});

        ring.path.add({middle + Vec3 {across, height, 0.f}, forwardAxis, outwards});
    }

    return ring;
}

void addShoulders(Ornament& eagle)
{
    constexpr auto exponent = 0.622f;
    constexpr auto middle = 0.179f;
    constexpr auto numRings = 3;
    constexpr auto spacing = 0.229f;
    constexpr auto narrowing = 0.033f;

    eagle.addPress(
        {0.9f, 1.f, exponent},
        {Rib::upright(-0.36f, middle, 1.f), Rib::upright(0.3f, middle, 0.935f)});

    for (auto index = 0; index < numRings; ++index)
    {
        auto forwards = (float) index * spacing - 0.259f;
        auto inwards = (float) index * narrowing;
        auto fold = Fold {0.87f - inwards, 0.97f - inwards, exponent};
        eagle.add(collarRing(eagle.origin + Vec3 {0.f, middle, forwards}, fold),
                  silver);
    }
}

void addWings(Ornament& eagle)
{
    constexpr auto numPlates = 5;

    for (auto side: bothSides)
        for (auto plate = 0; plate < numPlates; ++plate)
        {
            auto height = (float) plate * 0.205f - 0.624f;
            eagle.addBox({1.073f * side, height, -1.251f},
                         {1.074f, 0.183f, 2.484f},
                         turnedBy(-0.678f * side, -0.122f, 0.035f * side),
                         silver);
        }
}

void addEyes(Ornament& eagle)
{
    constexpr auto sideways = eacp::Maths::radians(90.f) - 0.172f;
    constexpr auto depth = 0.14f;

    for (auto side: bothSides)
    {
        auto rotation = turnedBy(sideways * side, 0.f, 0.f);

        auto onCheek = [&](float across, float height, float front)
        {
            return Vec3 {0.591f * side, 0.692f, 1.461f}
                   + rotation * Vec3 {across, height, front - depth * 0.5f};
        };

        auto addRim = [&](float height, float slant, float thickness, float front)
        {
            eagle.addBox(onCheek(0.f, height, front),
                         {0.9f, thickness, depth},
                         turnedBy(sideways * side, 0.f, slant),
                         silver);
        };

        eagle.addPrism({{-0.525f, side > 0.f ? -0.17f : 0.051f},
                        {0.525f, side > 0.f ? 0.051f : -0.17f},
                        {-0.516f * side, 0.167f}},
                       onCheek(0.f, 0.f, 0.063f),
                       rotation,
                       depth,
                       hollow);
        eagle.addPrism(
            {{-0.163f, 0.f}, {0.f, -0.095f}, {0.163f, 0.f}, {0.f, 0.095f}},
            onCheek(-0.217f * side, 0.011f, 0.11f),
            rotation,
            depth,
            silver);
        addRim(0.121f, 0.f, 0.036f, 0.086f);
        addRim(-0.062f, 0.074f * side, 0.046f, 0.079f);
    }
}

void addCapBase(Ornament& cap)
{
    constexpr auto steps = 16;
    constexpr auto hiddenHole = 0.05f;

    auto base = Sweep {{{-2.3f, hiddenHole},
                        {-2.3f, 0.45f},
                        {-1.4f, 0.66f},
                        {-0.72f, 1.03f},
                        {-0.27f, 1.45f},
                        {-0.04f, 1.54f},
                        {0.13f, 1.53f},
                        {0.26f, 1.34f},
                        {0.26f, hiddenHole}},
                       {},
                       true};

    for (auto step = 0; step < steps; ++step)
        base.path.add(
            {cap.origin,
             upAxis,
             Quat::fromAxisAngle(upAxis, turnOfStep(step, steps)) * forwardAxis});

    cap.add(std::move(base), silver);
}

struct LevelOval
{
    World::Ring around(const Vec3& middle, int steps) const
    {
        auto ring = World::Ring {};

        for (auto step = 0; step < steps; ++step)
        {
            auto turn = turnOfStep(step, steps);
            ring.add({middle.x + halfWidth * std::sin(turn),
                      middle.z + halfDepth * std::cos(turn)});
        }

        return ring;
    }

    float height;
    float halfWidth;
    float halfDepth;
};

void addLayer(Ornament& cap,
              const LevelOval& lower,
              const LevelOval& upper,
              float forwards,
              int steps,
              SrgbColour colour)
{
    auto middle = cap.origin + forwardAxis * forwards;
    cap.add(Frustum {middle.y + lower.height,
                     middle.y + upper.height,
                     lower.around(middle, steps),
                     upper.around(middle, steps)},
            colour);
}

void addDome(Ornament& cap)
{
    constexpr auto forwards = 0.24f;
    constexpr auto middle = 0.825f;
    constexpr auto size = Vec3 {0.639f, 0.462f, 0.971f};
    constexpr auto cuts = std::array {-0.345f, 0.f, 0.27f, 0.43f};

    auto ovalAt = [&](float cut)
    {
        auto share = std::sqrt(1.f - cut * cut / (size.y * size.y));
        return LevelOval {middle + cut, size.x * share, size.z * share};
    };

    for (auto index = 1; index < (int) cuts.size(); ++index)
        addLayer(
            cap, ovalAt(cuts[index - 1]), ovalAt(cuts[index]), forwards, 12, silver);
}

void addNose(Ornament& cap)
{
    constexpr auto steps = 12;
    constexpr auto back = 0.851f;

    struct Disc
    {
        float radius;
        float front;
        SrgbColour colour;
    };

    for (auto& [radius, front, colour]: {Disc {0.384f, 1.174f, graphite},
                                         Disc {0.338f, 1.225f, silver},
                                         Disc {0.237f, 1.251f, slate}})
    {
        auto circle = Fold {radius, radius, 1.f};
        auto outline = eacp::Vector<Slab::Corner> {};

        for (auto step = 0; step < steps; ++step)
            outline.add(circle.at(turnOfStep(step, steps)));

        cap.addPrism(
            outline, {0.f, 0.869f, (back + front) * 0.5f}, {}, front - back, colour);
    }
}

void addCapWings(Ornament& cap)
{
    constexpr auto numFeathers = 5;
    constexpr auto rake = 0.513f;

    for (auto side: bothSides)
        for (auto feather = 0; feather < numFeathers; ++feather)
        {
            auto across = 1.284f + 0.254f * (float) feather;
            auto backwards = across * rake;
            auto length = std::hypot(across, backwards);
            auto height = 0.631f + 0.219f * (float) feather;
            auto rotation = turnedBy(0.474f * side, 0.f, 0.086f * side);

            cap.addBox({side * across * 0.5f, height, 0.321f - backwards * 0.5f},
                       {length, 0.199f, 0.567f},
                       rotation,
                       silver);
            cap.addBox({side * (across * 0.5f + 0.066f),
                        height + 0.065f,
                        0.457f - backwards * 0.5f},
                       {length, 0.054f, 0.371f},
                       rotation,
                       silver);
        }
}

void addEagle(Ornament eagle)
{
    addHead(eagle);
    addShoulders(eagle);
    addWings(eagle);
    addEyes(eagle);
}

void addRadiatorCap(Ornament cap)
{
    constexpr auto discSteps = 16;
    constexpr auto discRadius = 1.165f;
    constexpr auto lidRadius = 1.146f;

    addCapBase(cap);
    addLayer(cap,
             {0.233f, discRadius, discRadius},
             {0.396f, discRadius, discRadius},
             0.f,
             discSteps,
             graphite);
    addLayer(cap,
             {0.366f, lidRadius, lidRadius},
             {0.487f, lidRadius, lidRadius},
             0.f,
             discSteps,
             silver);
    addDome(cap);
    addNose(cap);
    cap.addBox({0.f, 1.174f, 0.189f},
               {0.088f, 0.348f, 1.394f},
               turnedBy(0.f, 0.174f, 0.f),
               silver);
    addCapWings(cap);
}

void addEagles(eacp::Vector<Solid>& solids)
{
    constexpr auto height = 214.8f;
    constexpr auto fromMiddle = 8.68f;

    struct Parapet
    {
        float turn;
        float fromAxis;
    };

    for (auto& [turn, fromAxis]:
         {Parapet {0.f, 16.325f}, Parapet {2.f * eighthTurn, 13.75f}})
        for (auto side: bothSides)
            addEagle({solids,
                      Frame {{}, turn}.toWorld({side * fromMiddle, fromAxis}),
                      height,
                      turn + side * eighthTurn});
}

void addRadiatorCaps(eacp::Vector<Solid>& solids)
{
    constexpr auto height = 113.9f;
    constexpr auto corner = PointXZ {16.4f, 19.f};

    addRadiatorCap({solids, corner, height, eighthTurn});
    addRadiatorCap({solids, {corner.x, -corner.z}, height, 3.f * eighthTurn});
}
} // namespace ChryslerEagles

void addChryslerEagles(Landmark& landmark)
{
    ChryslerEagles::addEagles(landmark.solids);
    ChryslerEagles::addRadiatorCaps(landmark.solids);
}
} // namespace blendiny::Landmarks
