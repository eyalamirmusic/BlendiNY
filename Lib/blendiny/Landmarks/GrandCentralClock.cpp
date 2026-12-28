#include "GrandCentral.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace blendiny::Landmarks::GrandCentral
{
namespace
{
// The sizes and colours are from districts/central.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
using eacp::Maths::Vec3;

// Of the dial. The solids' heights are added to its own.
constexpr auto clockPlace = World::PointXZ {0.12f, 42.59f};
constexpr auto clockHeight = 36.99f;

constexpr auto gold = Shapes::SrgbColour {0xf4, 0xce, 0x84};
constexpr auto darkGlass = Shapes::SrgbColour {0x17, 0x17, 0x23};
constexpr auto blueGlass = Shapes::SrgbColour {0x21, 0x43, 0x5e};
constexpr auto litGlass = Shapes::SrgbColour {0xff, 0xfa, 0xe5};

// The points of a level oval, starting outwards and going round to the right.
template <typename Place>
void addOvalRow(Loft& loft, const Place& place)
{
    for (auto step = 0; step < loft.pointsPerRow; ++step)
    {
        auto turn =
            eacp::Maths::radians(360.f * (float) step / (float) loft.pointsPerRow);
        loft.points.add({.at = place(std::sin(turn), std::cos(turn))});
    }
}

struct ClockGroup
{
    void addBox(const Vec3& middle,
                const Vec3& size,
                Shapes::SrgbColour colour = stone)
    {
        solids.add({.shape = box(raised(middle), size), .colour = colour});
    }

    void addDisc(float radius, float back, float front, Shapes::SrgbColour colour)
    {
        constexpr auto numCorners = 40;
        auto disc = Slab {.outline = {}, .back = back, .front = front};

        for (auto corner = 0; corner < numCorners; ++corner)
        {
            auto turn = eacp::Maths::radians(360.f * (float) corner / numCorners);
            disc.outline.add(
                {radius * std::cos(turn), clockHeight + radius * std::sin(turn)});
        }

        solids.add({.shape = std::move(disc), .colour = colour});
    }

    void addHoop(float inside,
                 float outside,
                 float back,
                 float front,
                 Shapes::SrgbColour colour)
    {
        constexpr auto numStations = 40;
        auto width = outside - inside;
        auto hoop = Sweep {.section = {{0.f, back, {}},
                                       {0.f, front, {}},
                                       {width, front, {}},
                                       {width, back, {}}},
                           .path = {},
                           .isRing = true};

        for (auto station = 0; station < numStations; ++station)
        {
            auto turn = eacp::Maths::radians(360.f * (float) station / numStations);
            auto up = Vec3 {std::sin(turn), std::cos(turn), 0.f};
            hoop.path.add({.at = raised(up * inside),
                           .upwards = up,
                           .outwards = {0.f, 0.f, 1.f}});
        }

        solids.add({.shape = std::move(hoop), .colour = colour});
    }

    struct Hand
    {
        float hours = 0.f;
        float from = 0.f;
        float to = 0.f;
        float widthAtFoot = 0.f;
        float widthAtTip = 0.f;
        float front = 0.f;
    };

    // Lies on the dial and points to an hour.
    void addHand(const Hand& hand, Shapes::SrgbColour colour)
    {
        auto turn = eacp::Maths::radians(hand.hours * 30.f);
        auto sine = std::sin(turn);
        auto cosine = std::cos(turn);

        auto corner = [&](float along, float across) -> Slab::Corner
        {
            return {along * sine + across * cosine,
                    clockHeight + along * cosine - across * sine};
        };

        auto foot = hand.widthAtFoot * 0.5f;
        auto tip = hand.widthAtTip * 0.5f;
        solids.add({.shape = Slab {.outline = {corner(hand.from, -foot),
                                               corner(hand.from, foot),
                                               corner(hand.to, tip),
                                               corner(hand.to, -tip)},
                                   .back = 2.05f,
                                   .front = hand.front},
                    .colour = colour});
    }

    // Half its size to every side, rolled to the left seen from outside.
    void addOvoid(const Vec3& middle,
                  const Vec3& reach,
                  float roll = 0.f,
                  Shapes::SrgbColour colour = stone)
    {
        constexpr auto numRows = 6;
        auto cosine = std::cos(roll);
        auto sine = std::sin(roll);
        auto ovoid = Loft {.points = {}, .pointsPerRow = 10, .rowsAreRings = true};

        for (auto row = 0; row <= numRows; ++row)
        {
            auto rise =
                eacp::Maths::radians(180.f * (float) row / (float) numRows - 90.f);
            auto isPole = row == 0 || row == numRows;
            auto girth = isPole ? 0.f : std::cos(rise);
            auto up = std::sin(rise) * reach.y;

            addOvalRow(ovoid,
                       [&](float right, float outwards)
                       {
                           auto across = right * girth * reach.x;
                           return raised(middle
                                         + Vec3 {across * cosine - up * sine,
                                                 across * sine + up * cosine,
                                                 outwards * girth * reach.z});
                       });
        }

        solids.add({.shape = std::move(ovoid), .colour = colour});
    }

    void addLimb(const Vec3& from,
                 const Vec3& to,
                 float radius,
                 Shapes::SrgbColour colour = stone)
    {
        using eacp::Maths::normalize;
        constexpr auto shares = std::array {std::pair {-0.05f, 0.5f},
                                            std::pair {0.25f, 1.1f},
                                            std::pair {0.65f, 0.95f},
                                            std::pair {1.04f, 0.5f}};

        auto along = normalize(to - from);
        auto isUpright = std::abs(along.y) > 0.7f;
        auto reference = isUpright ? Vec3 {0.f, 0.f, 1.f} : Vec3 {0.f, 1.f, 0.f};
        auto side = normalize(cross(reference, along));
        auto front = cross(along, side);
        auto limb = Loft {
            .points = {}, .pointsPerRow = 8, .rowsAreRings = true, .hasCaps = true};

        for (auto [share, girth]: shares)
            addOvalRow(limb,
                       [&](float right, float outwards)
                       {
                           auto middle = from + (to - from) * share;
                           auto reach =
                               cross(along, front) * right + front * outwards;
                           return raised(middle + reach * (radius * girth));
                       });

        solids.add({.shape = std::move(limb), .colour = colour});
    }

    struct Girth
    {
        float height = 0.f;
        float across = 0.f;
        float outwards = 0.f;
        float shift = 0.f;
    };

    template <std::size_t numGirths>
    void addTorso(float x, float z, const std::array<Girth, numGirths>& girths)
    {
        auto torso = Loft {
            .points = {}, .pointsPerRow = 12, .rowsAreRings = true, .hasCaps = true};

        for (auto& girth: girths)
            addOvalRow(torso,
                       [&](float right, float outwards)
                       {
                           return raised({x + girth.shift + right * girth.across,
                                          girth.height,
                                          z + outwards * girth.outwards});
                       });

        solids.add({.shape = std::move(torso), .colour = stone});
    }

    static Vec3 raised(const Vec3& point)
    {
        return point + Vec3 {0.f, clockHeight, 0.f};
    }

    eacp::Vector<Solid> solids {};
};

// The plinth with the station's name, and the round pediment around the clock.
void addPlinth(ClockGroup& group)
{
    constexpr auto tablet = Shapes::SrgbColour {0xa6, 0x9a, 0x86};
    constexpr auto pedimentFoot = clockHeight - 2.49f;
    constexpr auto pediment =
        Arch {.halfWidth = 9.15f, .top = pedimentFoot + 3.58f, .rise = 3.58f};

    group.addBox({0.f, -4.31f, 0.05f}, {18.3f, 3.82f, 2.65f});
    group.addBox({0.f, -4.27f, 1.36f}, {15.02f, 2.78f, 0.12f}, tablet);
    group.addBox({0.f, -5.79f, 1.1f}, {18.34f, 0.25f, 1.1f});
    group.addBox({0.f, -2.61f, 0.35f}, {19.08f, 0.41f, 3.11f}, pale);

    for (auto side: {-1.f, 1.f})
        group.addBox({side * 8.33f, -4.23f, 1.31f}, {1.26f, 3.21f, 0.71f}, granite);

    auto field = archedPanel({.across = 0.f,
                              .foot = pedimentFoot,
                              .width = 2.f * pediment.halfWidth + 0.2f,
                              .height = pediment.rise + 0.1f,
                              .wall = 0.355f,
                              .proud = 0.955f,
                              .rise = pediment.rise + 0.1f,
                              .steps = 24});

    group.solids.add({.shape = std::move(field), .colour = stone});
    group.solids.add(
        {.shape = mouldingAround(pediment,
                                 {.width = 0.33f, .back = -0.12f, .front = 1.79f}),
         .colour = stone});
    group.solids.add(
        {.shape = mouldingAround(
             {.halfWidth = 9.4f, .top = pediment.top + 0.3f, .rise = 3.88f},
             {.width = 0.19f, .back = -0.2f, .front = 1.92f}),
         .colour = pale});
}

void addDial(ClockGroup& group)
{
    constexpr auto tenPastTen = 10.f + 1.f / 6.f;
    constexpr auto shadedStone = Shapes::SrgbColour {0xb5, 0xa6, 0x93};

    group.addDisc(2.72f, -0.6f, 1.96f, stone);
    group.addDisc(2.f, 1.5f, 2.08f, darkGlass);
    group.addDisc(1.09f, 1.5f, 2.1f, blueGlass);
    group.addHoop(2.02f, 2.19f, 1.87f, 2.18f, granite);
    group.addHoop(2.19f, 2.64f, 1.4f, 2.17f, shadedStone);
    group.addHoop(1.93f, 2.03f, 1.9f, 2.21f, gold);
    group.addHoop(1.06f, 1.12f, 1.9f, 2.12f, gold);

    for (auto hour = 0; hour < 12; ++hour)
        group.addHand({.hours = (float) hour,
                       .from = 1.2f,
                       .to = 1.75f,
                       .widthAtFoot = hour % 3 == 0 ? 0.2f : 0.11f,
                       .widthAtTip = hour % 3 == 0 ? 0.26f : 0.15f,
                       .front = 2.12f},
                      litGlass);

    group.addHand({.hours = tenPastTen,
                   .from = -0.37f,
                   .to = 1.24f,
                   .widthAtFoot = 0.17f,
                   .widthAtTip = 0.06f,
                   .front = 2.2f},
                  gold);
    group.addHand({.hours = 2.f,
                   .from = -0.37f,
                   .to = 1.72f,
                   .widthAtFoot = 0.12f,
                   .widthAtTip = 0.04f,
                   .front = 2.24f},
                  gold);
    group.addDisc(0.16f, 2.05f, 2.4f, gold);
}

// With his cloak and the eagle behind him.
void addMercury(ClockGroup& group)
{
    group.addOvoid({0.f, 4.39f, 0.14f}, {1.39f, 2.12f, 1.09f}, 0.f, granite);
    group.addOvoid({-0.16f, 8.79f, 0.37f}, {2.09f, 1.33f, 0.76f}, 0.f, granite);
    group.addTorso(0.f,
                   1.25f,
                   std::array {ClockGroup::Girth {6.1f, 0.6f, 0.5f, 0.f},
                               ClockGroup::Girth {6.97f, 0.95f, 0.59f, 0.f},
                               ClockGroup::Girth {7.71f, 0.64f, 0.51f, -0.13f},
                               ClockGroup::Girth {8.75f, 1.02f, 0.64f, 0.f},
                               ClockGroup::Girth {9.26f, 1.21f, 0.59f, 0.f},
                               ClockGroup::Girth {9.49f, 0.41f, 0.31f, 0.f},
                               ClockGroup::Girth {9.9f, 0.31f, 0.26f, 0.f}});

    group.addOvoid({-0.14f, 10.11f, 1.54f}, {0.53f, 0.67f, 0.53f}, 0.25f);
    group.addOvoid({-0.1f, 10.39f, 1.51f}, {0.67f, 0.41f, 0.68f}, 0.18f, granite);

    group.addLimb({-0.73f, 6.86f, 1.26f}, {-0.54f, 2.64f, 2.13f}, 0.36f);
    group.addLimb({0.41f, 6.88f, 1.46f}, {1.15f, 5.34f, 1.88f}, 0.42f);
    group.addLimb({1.15f, 5.34f, 1.88f}, {2.11f, 3.2f, 1.67f}, 0.27f);

    for (auto side: {-1.f, 1.f})
    {
        auto hand = side > 0.f ? 2.76f : 3.47f;
        group.addOvoid(
            {side * 2.96f, 5.91f, 0.43f}, {2.72f, 0.61f, 0.78f}, side * 0.12f);
        group.addLimb(
            {side * 0.75f, 9.15f, 1.13f}, {side * 2.09f, 9.16f, 1.18f}, 0.34f);
        group.addLimb(
            {side * 2.09f, 9.16f, 1.18f}, {side * hand, 9.82f, 1.56f}, 0.23f);
        group.addOvoid({side * hand, 9.88f, 1.57f}, {0.31f, 0.24f, 0.26f});
    }

    group.addLimb({1.56f, 7.11f, 1.53f}, {3.17f, 10.46f, 1.69f}, 0.09f, granite);
}

// Hercules on the left and Minerva on the right.
void addSeatedFigures(ClockGroup& group)
{
    for (auto side: {-1.f, 1.f})
    {
        group.addOvoid(
            {side * 5.29f, 2.45f, 0.46f}, {1.28f, 1.19f, 1.06f}, -side * 0.5f);
        group.addOvoid({side * 3.94f, 2.46f, 0.08f},
                       {1.39f, 1.06f, 0.89f},
                       side * 0.61f,
                       granite);
        group.addOvoid(
            {side * 5.21f, 4.06f, 0.59f}, {0.53f, 0.69f, 0.53f}, side * 0.26f);
        group.addOvoid(
            {side * 6.42f, 1.36f, 0.49f}, {2.97f, 0.91f, 1.13f}, -side * 0.51f);
    }

    group.addTorso(-4.41f,
                   0.96f,
                   std::array {ClockGroup::Girth {1.48f, 0.82f, 0.51f, 0.43f},
                               ClockGroup::Girth {2.14f, 0.74f, 0.58f, 0.12f},
                               ClockGroup::Girth {3.19f, 1.17f, 0.61f, -0.08f},
                               ClockGroup::Girth {3.73f, 0.86f, 0.48f, -0.13f},
                               ClockGroup::Girth {3.92f, 0.44f, 0.36f, -0.39f}});
    group.addLimb({-3.75f, 3.64f, 1.f}, {-2.28f, 3.19f, 1.01f}, 0.32f);
    group.addLimb({-2.28f, 3.19f, 1.01f}, {-1.26f, 4.53f, 0.73f}, 0.25f);
    group.addLimb({-5.25f, 3.24f, 0.8f}, {-6.23f, 2.29f, 1.14f}, 0.26f);
    group.addLimb({-6.23f, 2.29f, 1.14f}, {-6.81f, 2.73f, 1.29f}, 0.21f);

    for (auto x: {-5.06f, -6.64f})
        group.addLimb(
            {x, 1.43f, 1.21f}, {x - 0.95f, x < -6.f ? -0.53f : 0.11f, 1.29f}, 0.3f);

    group.addOvoid({4.51f, 2.71f, 0.91f}, {1.13f, 1.43f, 0.79f}, -0.34f);
    group.addLimb({3.82f, 3.31f, 0.97f}, {2.97f, 2.48f, 1.14f}, 0.27f);
    group.addLimb({2.97f, 2.48f, 1.14f}, {1.81f, 2.91f, 1.77f}, 0.19f);
    group.addLimb({5.31f, 3.21f, 0.96f}, {6.25f, 2.51f, 1.24f}, 0.27f);
    group.addOvoid({6.35f, 1.61f, 1.14f}, {0.59f, 0.93f, 0.76f});
    group.addOvoid({7.61f, 1.56f, 0.08f}, {0.84f, 0.84f, 0.84f}, 0.f, granite);
}
} // namespace

Sweep mouldingAround(const Arch& arch, const Moulding& moulding)
{
    auto [width, back, front, steps] = moulding;
    auto sweep = Sweep {.section = {{0.f, back, {}},
                                    {0.f, front, {}},
                                    {width, front, {}},
                                    {width, back, {}}},
                        .path = {}};

    for (auto step = 0; step <= steps; ++step)
    {
        auto turn =
            eacp::Maths::radians(180.f * (float) step / (float) steps - 90.f);
        auto [across, height] = arch.at(turn);
        auto up = eacp::Maths::normalize(
            Vec3 {arch.rise * std::sin(turn), arch.halfWidth * std::cos(turn), 0.f});
        sweep.path.add({.at = {across, height, 0.f},
                        .upwards = up,
                        .outwards = {0.f, 0.f, 1.f}});
    }

    return sweep;
}

void addClock(Landmark& landmark)
{
    auto group = ClockGroup {};
    addPlinth(group);
    addDial(group);
    addMercury(group);
    addSeatedFigures(group);

    landmark.solidGroups.add(
        {.places = {{clockPlace}}, .solids = std::move(group.solids)});
}
} // namespace blendiny::Landmarks::GrandCentral
