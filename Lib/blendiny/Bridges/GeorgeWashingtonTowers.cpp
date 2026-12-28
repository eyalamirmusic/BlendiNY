#include "GeorgeWashingtonTowers.h"

#include "Supports.h"

#include <array>
#include <cmath>
#include <utility>

namespace blendiny::Bridges
{
// Ported from districts/bridges.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md.
namespace
{
constexpr auto georgeWashingtonSides = std::array {-1.f, 1.f};

// Four legs of open steel that lean towards each other, on two stone footings.
class GeorgeWashingtonTower
{
public:
    GeorgeWashingtonTower(Bridge& bridgeToUse, float stationToUse)
        : bridge(bridgeToUse)
        , station(stationToUse)
        , road(bridge.road.heightAt(station))
        , levels {
              5.8f, 23.f, 42.f, road - 2.f, road + 23.f, 111.f, 134.f, 156.f, 177.5f}
    {
    }

    void add()
    {
        for (auto side: georgeWashingtonSides)
        {
            addFooting(side);
            addHead(side);

            for (auto end: georgeWashingtonSides)
                addLeg(side, end);
        }

        for (auto level = 0; level < numStoreys; ++level)
            addStorey(level);

        for (auto end: georgeWashingtonSides)
        {
            addArch(
                {18.f, road + 27.f, 12.f}, end * 7.86f, 1.53f, bridge.steel.edge);
            addArch({18.3f, 59.4f, 16.4f}, end * 9.01f, 1.58f, bridge.steel.plain);
            addBar({-18.f, 181.f, end * 4.91f},
                   {18.f, 181.f, end * 4.91f},
                   2.46f,
                   bridge.steel.edge);
        }
    }

private:
    static constexpr auto top = 184.1f;
    static constexpr auto numStoreys = 8;

    // Both decks pass through it, so nothing crosses it from side to side.
    static constexpr auto roadStorey = 3;

    // In places of the tower's own, x is the offset and z is along the axis from
    // the tower's middle.
    static Vec3 legAt(float height, float side, float end)
    {
        auto share = height / top;
        return {
            side * (22.96f - 4.7f * share), height, end * (10.8f - 5.93f * share)};
    }

    void addBar(const Vec3& from, const Vec3& to, float thickness, SrgbColour colour)
    {
        bridge.add(station,
                   {Landmarks::Beam {bridge.at(from.x, from.y, station + from.z),
                                     bridge.at(to.x, to.y, station + to.z),
                                     thickness},
                    colour});
    }

    void addFooting(float side)
    {
        constexpr auto offset = 22.65f;
        constexpr auto middle = 1.f;
        constexpr auto size = Vec3 {11.3f, 10.6f, 25.9f};

        addStone(bridge, station, side * offset, middle, size);
        bridge.footprints.add(
            {station, side * offset, size.z, size.x, middle + size.y * 0.5f});
    }

    void addHead(float side)
    {
        constexpr auto offset = 17.58f;
        constexpr auto capHeight = 0.8f;

        addStone(bridge,
                 station,
                 side * offset,
                 180.08f,
                 {7.45f, 6.81f, 12.8f},
                 bridge.steel.plain);
        addStone(bridge,
                 station,
                 side * offset,
                 top - capHeight * 0.5f,
                 {7.8f, capHeight, 13.8f},
                 bridge.steel.edge);
    }

    void addLeg(float side, float end)
    {
        constexpr auto postOffset = 2.3f;
        constexpr auto postThickness = 1.18f;

        auto foot = legAt(levels.front(), side, end);
        auto head = legAt(levels.back(), side, end);

        for (auto post: {-postOffset, postOffset})
            addBar({foot.x + post, foot.y, foot.z},
                   {head.x + post, head.y, head.z},
                   postThickness,
                   bridge.steel.edge);

        for (auto level = 0; level < numStoreys; ++level)
            addLacing(level, side, end);
    }

    void addLacing(int level, float side, float end)
    {
        constexpr auto numCrosses = 4;
        constexpr auto reach = 2.26f;
        constexpr auto thickness = 0.29f;

        auto placeAt = [&](int cross)
        {
            auto share = (float) cross / (float) numCrosses;
            auto height = std::lerp(bottomOf(level), topOf(level), share);
            return legAt(height, side, end);
        };

        for (auto cross = 0; cross < numCrosses; ++cross)
        {
            auto from = placeAt(cross);
            auto to = placeAt(cross + 1);

            for (auto across: {-reach, reach})
                addBar({from.x + across, from.y, from.z},
                       {to.x - across, to.y, to.z},
                       thickness,
                       bridge.steel.dark);
        }
    }

    void addStorey(int level)
    {
        constexpr auto strutThickness = 1.04f;
        constexpr auto braceThickness = 1.16f;

        auto bottom = bottomOf(level);
        auto ceiling = topOf(level);

        for (auto side: georgeWashingtonSides)
        {
            addBar(legAt(bottom, side, -1.f),
                   legAt(bottom, side, 1.f),
                   strutThickness,
                   bridge.steel.plain);

            for (auto end: georgeWashingtonSides)
                addBar(legAt(bottom, side, end),
                       legAt(ceiling, side, -end),
                       braceThickness,
                       bridge.steel.plain);
        }

        if (level != roadStorey)
            for (auto end: georgeWashingtonSides)
                addCrossing(level, end);
    }

    // From the legs on one side of the road to those on the other.
    void addCrossing(int level, float end)
    {
        constexpr auto braceThickness = 1.25f;
        constexpr auto strutThickness = 1.38f;

        for (auto side: georgeWashingtonSides)
            addBar(legAt(bottomOf(level), side, end),
                   legAt(topOf(level), -side, end),
                   braceThickness,
                   bridge.steel.plain);

        auto left = legAt(topOf(level), -1.f, end);
        auto right = legAt(topOf(level), 1.f, end);
        addBar(left, right, strutThickness, bridge.steel.edge);
        addGirder(left, right);
    }

    // Hangs under the strut between the two places.
    void addGirder(const Vec3& left, const Vec3& right)
    {
        constexpr auto numWebs = 14;
        constexpr auto depth = 3.2f;
        constexpr auto webThickness = 0.38f;
        constexpr auto chordDepth = 3.28f;
        constexpr auto chordThickness = 0.48f;

        auto below = [](const Vec3& place, float drop)
        { return Vec3 {place.x, place.y - drop, place.z}; };

        addBar(below(left, chordDepth),
               below(right, chordDepth),
               chordThickness,
               bridge.steel.plain);

        auto jointAt = [&](int joint)
        {
            auto share = (float) joint / (float) numWebs;
            auto place = left + (right - left) * share;
            return below(place, joint % 2 == 0 ? depth : 0.f);
        };

        for (auto web = 0; web < numWebs; ++web)
            addBar(jointAt(web), jointAt(web + 1), webThickness, bridge.steel.edge);
    }

    void addArch(const Landmarks::Arch& arch,
                 float along,
                 float thickness,
                 SrgbColour colour)
    {
        constexpr auto numSteps = 22;
        constexpr auto quarterTurn = eacp::Maths::radians(90.f);
        constexpr auto towardsManhattan = Vec3 {0.f, 0.f, 1.f};

        auto half = thickness * 0.5f;
        auto sweep = Landmarks::Sweep {
            {{-half, -half}, {-half, half}, {half, half}, {half, -half}}, {}};

        for (auto step = 0; step <= numSteps; ++step)
        {
            auto turn = quarterTurn * (float) (2 * step - numSteps) / numSteps;
            auto [offset, height] = arch.at(turn);
            auto away = Vec3 {
                std::sin(turn) * arch.rise, std::cos(turn) * arch.halfWidth, 0.f};

            sweep.path.add({bridge.at(offset, height, station + along),
                            eacp::Maths::normalize(away),
                            towardsManhattan});
        }

        bridge.add(station, {std::move(sweep), colour});
    }

    float bottomOf(int level) const { return levels[(std::size_t) level]; }
    float topOf(int level) const { return levels[(std::size_t) level + 1]; }

    Bridge& bridge;
    float station = 0.f;

    // The height of the lower road.
    float road = 0.f;

    std::array<float, numStoreys + 1> levels;
};
} // namespace

void addGeorgeWashingtonTowers(Bridge& bridge)
{
    for (auto station: {bridge.ends.nearTower, bridge.ends.farTower})
        GeorgeWashingtonTower {bridge, station}.add();
}
} // namespace blendiny::Bridges
