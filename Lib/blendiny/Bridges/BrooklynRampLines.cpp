#include "BrooklynRamps.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace blendiny::Bridges
{
// Ported from districts/brooklynApproach.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace
{
struct SurveyedRampPoint
{
    float offset = 0.f;
    float station = 0.f;
    float height = 0.f;
    float halfWidth = 0.f;
};

constexpr auto centreStreetEntry = std::to_array<SurveyedRampPoint>({
    {6.983f, 11.304f, 12.368f, 2.092f},
    {6.886f, 22.499f, 12.432f, 2.011f},
    {6.423f, 31.856f, 12.49f, 2.041f},
    {5.846f, 38.479f, 12.531f, 2.051f},
    {4.782f, 42.f, 12.553f, 1.711f},
});

constexpr auto cycleEntry = std::to_array<SurveyedRampPoint>({
    {-95.622f, -8.174f, 12.368f, 1.472f}, {-92.8f, -7.675f, 12.411f, 1.514f},
    {-88.318f, -6.924f, 12.544f, 1.559f}, {-79.156f, -5.621f, 12.546f, 1.578f},
    {-72.58f, -4.267f, 12.542f, 1.579f},  {-67.026f, -2.815f, 12.546f, 1.588f},
    {-62.874f, -.2f, 12.549f, 1.574f},    {-58.497f, 2.084f, 12.551f, 1.561f},
    {-53.844f, 3.712f, 12.54f, 1.589f},   {-47.697f, 4.988f, 12.544f, 1.61f},
    {-39.328f, 5.85f, 12.543f, 1.636f},   {-29.67f, 7.214f, 12.551f, 1.633f},
    {-23.44f, 10.85f, 12.556f, 1.63f},    {-18.1f, 16.49f, 12.558f, 1.626f},
    {-14.954f, 19.889f, 12.555f, 1.683f}, {-11.434f, 23.712f, 12.562f, 1.642f},
    {-7.829f, 29.412f, 12.597f, 1.623f},  {-5.611f, 35.372f, 12.619f, 1.612f},
    {-5.123f, 39.712f, 12.662f, 1.612f},  {-4.679f, 43.716f, 12.735f, 1.611f},
    {-4.473f, 48.327f, 12.801f, 1.612f},  {-4.411f, 54.f, 12.8964f, 1.62f},
});

constexpr auto centreStreetExit = std::to_array<SurveyedRampPoint>({
    {-7.7445f, 54.f, 12.8964f, 1.7135f},
    {-7.954f, 48.441f, 12.693f, 1.839f},
    {-9.571f, 42.719f, 12.517f, 1.996f},
    {-12.113f, 36.147f, 12.414f, 2.011f},
    {-16.437f, 29.867f, 12.391f, 2.032f},
    {-20.033f, 24.79f, 12.381f, 2.044f},
    {-29.84f, 16.842f, 12.38f, 1.958f},
    {-37.376f, 12.458f, 12.378f, 1.92f},
    {-46.97f, 9.354f, 12.373f, 1.651f},
    {-54.22f, 7.594f, 12.369f, 1.632f},
    {-60.083f, 5.75f, 12.364f, 1.737f},
    {-64.763f, 3.064f, 12.361f, 1.706f},
    {-67.44f, 1.498f, 12.359f, 1.732f},
    {-70.1999f, .699f, 12.355f, 1.741f},
});

constexpr auto parkRowLoop = std::to_array<SurveyedRampPoint>({
    {-11.254f, 112.f, 15.93f, 1.796f},   {-11.63f, 101.44f, 15.646f, 1.938f},
    {-14.29f, 78.78f, 14.727f, 2.042f},  {-17.35f, 71.34f, 14.262f, 2.052f},
    {-20.22f, 66.07f, 13.956f, 2.062f},  {-23.42f, 62.04f, 13.689f, 2.073f},
    {-29.44f, 57.2f, 13.321f, 2.076f},   {-34.07f, 54.94f, 13.12f, 2.079f},
    {-39.03f, 53.54f, 12.891f, 2.083f},  {-44.16f, 53.03f, 12.757f, 2.086f},
    {-53.2f, 55.23f, 12.631f, 2.089f},   {-57.68f, 57.42f, 12.537f, 2.091f},
    {-61.73f, 60.35f, 12.49f, 2.094f},   {-65.2f, 63.93f, 12.45f, 2.094f},
    {-69.25f, 69.92f, 12.413f, 2.094f},  {-70.7f, 76.12f, 12.395f, 2.094f},
    {-70.53f, 82.49f, 12.391f, 2.094f},  {-68.76f, 88.61f, 12.383f, 2.093f},
    {-66.74f, 92.35f, 12.377f, 2.09f},   {-60.95f, 98.54f, 12.366f, 2.087f},
    {-53.42f, 102.43f, 12.349f, 2.069f},
});

constexpr auto parkRowEntry = std::to_array<SurveyedRampPoint>({
    {65.78f, -4.78f, 12.373f, 1.909f},
    {56.67f, 2.59f, 12.436f, 1.924f},
    {51.45f, 8.42f, 12.523f, 1.939f},
    {46.94f, 15.31f, 12.716f, 1.94f},
    {41.85f, 27.27f, 13.024f, 1.953f},
    {39.75f, 35.69f, 13.589f, 1.967f},
    {36.54f, 53.54f, 14.593f, 1.988f},
    {33.09f, 66.53f, 15.302f, 1.994f},
    {26.311f, 84.503f, 15.678f, 1.991f},
    {19.26f, 101.57f, 15.891f, 1.934f},
    {12.35f, 121.01f, 15.936f, 1.963f},
    {9.212f, 133.314f, 15.995f, 1.863f},
    {7.9435f, 143.f, 16.011f, 1.4505f},
});

float distanceBetween(const SurveyedRampPoint& a, const SurveyedRampPoint& b)
{
    return std::hypot(a.offset - b.offset, a.station - b.station);
}

// Smooth through all the points, between points `index` and `index + 1`.
BrooklynRampRow
    rampRowAt(std::span<const SurveyedRampPoint> points, int index, float share)
{
    auto pointAt = [&](int wanted)
    { return points[(std::size_t) std::clamp(wanted, 0, (int) points.size() - 1)]; };

    auto before = pointAt(index - 1);
    auto from = pointAt(index);
    auto to = pointAt(index + 1);
    auto after = pointAt(index + 2);

    auto length = distanceBetween(from, to);
    auto bend = share * (1.f - share);
    auto startPull =
        bend * (1.f - share) * length / (distanceBetween(before, from) + length);
    auto endPull = bend * share * length / (distanceBetween(to, after) + length);
    auto eased = share * share * (3.f - 2.f * share);

    auto valueOf = [&](float SurveyedRampPoint::* member)
    {
        return std::lerp(from.*member, to.*member, eased)
               + startPull * (to.*member - before.*member)
               - endPull * (after.*member - from.*member);
    };

    return {.node = (float) index + share,
            .offset = valueOf(&SurveyedRampPoint::offset),
            .station = valueOf(&SurveyedRampPoint::station),
            .height = valueOf(&SurveyedRampPoint::height),
            .halfWidth = std::lerp(from.halfWidth, to.halfWidth, share)};
}

void turnAlongTheRamp(eacp::Vector<BrooklynRampRow>& rows)
{
    for (auto index = 0; index < rows.size(); ++index)
    {
        auto& before = rows[std::max(index - 1, 0)];
        auto& after = rows[std::min(index + 1, rows.size() - 1)];
        rows[index].heading =
            std::atan2(after.offset - before.offset, after.station - before.station);
    }
}

BrooklynRamp rampThrough(std::span<const SurveyedRampPoint> points,
                         const RoadLine& road,
                         BrooklynRamp ramp)
{
    constexpr auto longestStep = 3.79f;
    constexpr auto fewestSteps = 3;

    for (auto index = 0; index + 1 < (int) points.size(); ++index)
    {
        auto length = distanceBetween(points[(std::size_t) index],
                                      points[(std::size_t) index + 1]);
        auto numSteps = std::max(fewestSteps, (int) std::ceil(length / longestStep));

        for (auto step = 0; step < numSteps; ++step)
            ramp.rows.add(rampRowAt(points, index, (float) step / (float) numSteps));
    }

    ramp.rows.add(rampRowAt(points, (int) points.size() - 2, 1.f));
    turnAlongTheRamp(ramp.rows);

    auto& join = ramp.climbs ? ramp.rows.back() : ramp.rows.front();
    join.height = road.heightAt(join.station);
    join.heading = ramp.climbs ? 0.f : eacp::Maths::radians(180.f);
    return ramp;
}
} // namespace

BridgePoint BrooklynRampRow::aside(float metres) const
{
    return {offset + metres * std::cos(heading),
            station - metres * std::sin(heading)};
}

const BrooklynRampRow& BrooklynRamp::streetEnd() const
{
    return climbs ? rows.front() : rows.back();
}

const BrooklynRampRow& BrooklynRamp::bridgeEnd() const
{
    return climbs ? rows.back() : rows.front();
}

eacp::Vector<BrooklynRamp> brooklynRamps(const RoadLine& road)
{
    constexpr auto beforeTheStreetsLanes = 11.7f;

    return {
        rampThrough(centreStreetEntry, road, {.name = "Centre Street entry"}),
        rampThrough(cycleEntry,
                    road,
                    {.name = "cycle entry", .kind = BrooklynRampKind::CycleLane}),
        rampThrough(centreStreetExit,
                    road,
                    {.name = "Centre Street exit",
                     .climbs = false,
                     .lastWalledNode = beforeTheStreetsLanes}),
        rampThrough(
            parkRowLoop,
            road,
            {.name = "Park Row loop", .climbs = false, .columnNodes = {10.f / 7.f}}),
        rampThrough(
            parkRowEntry,
            road,
            {.name = "Park Row entry", .columnNodes = {6.f, 7.f, 8.f, 10.f}})};
}

float brooklynStreetAt(const World::Terrain& terrain, World::PointXZ point)
{
    constexpr auto belowTerrain = 0.15f;
    return terrain.heightAt(point) - belowTerrain;
}
} // namespace blendiny::Bridges
