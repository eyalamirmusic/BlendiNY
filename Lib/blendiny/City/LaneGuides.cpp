// Ported from lanes() in city/pavement.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
#include "LaneGuides.h"

#include <blendiny/World/Angles.h>

#include <algorithm>
#include <cmath>

namespace blendiny::City
{
using Render::LaneCell;
using Render::laneCellSize;
using World::MarkingType;
using World::PointXZ;
using World::RoadMarking;

namespace
{
// Metres to either side of a traffic lane's centre that it can wear.
constexpr auto laneGuideReach = 3.86f;
constexpr auto paintedGuideReach = 2.27f;

// How far wheels go on past the last dash, to the stop line and into the crossing.
constexpr auto reachPastPaint = 7.72f;

constexpr auto shortestLanePiece = 0.7f;
constexpr auto shortestLaneMarking = 6.53f;

struct GuidedPlace
{
    // To the driver's right.
    float across = 0.f;
    float along = 0.f;
};

GuidedPlace placeBeside(PointXZ place, PointXZ start, PointXZ direction)
{
    auto x = place.x - start.x;
    auto z = place.z - start.z;
    return {z * direction.x - x * direction.z, x * direction.x + z * direction.z};
}

void addTrafficLane(eacp::Vector<LaneGuide>& guides, const World::TrafficLane& lane)
{
    for (auto index = 1; index < lane.path.size(); ++index)
    {
        auto start = lane.path[index - 1];
        auto end = lane.path[index];
        auto x = end.x - start.x;
        auto z = end.z - start.z;
        auto length = std::hypot(x, z);

        if (length >= shortestLanePiece)
            guides.add({.start = start,
                        .unitDirection = {x / length, z / length},
                        .length = length});
    }
}

bool isBetweenLanes(const RoadMarking& marking)
{
    return marking.type == MarkingType::DoubleYellowLine
           || marking.type == MarkingType::DashedLine;
}

struct LaneSides
{
    float left = 0.f;
    float right = 0.f;
};

// How far the middles of the lanes beside a line lie from it, 0 for no lane.
LaneSides lanesBeside(const RoadMarking& line,
                      const eacp::Vector<RoadMarking>& markings)
{
    constexpr auto largestTurn = 0.0058f;
    constexpr auto largestShift = 1.28f;
    constexpr auto narrowestLane = 1.875f;
    constexpr auto widestLane = 4.31f;
    constexpr auto widestCycleway = 2.79f;

    auto usual = line.type == MarkingType::DoubleYellowLine ? 1.739f : 1.562f;
    auto sides = LaneSides {-usual, usual};
    auto direction = World::localZAxis(line.yaw);

    for (auto& other: markings)
    {
        auto isLane = other.type >= MarkingType::DoubleYellowLine
                      && other.type <= MarkingType::BusLane;

        if (&other == &line || !isLane
            || std::abs(line.yaw - other.yaw) > largestTurn)
            continue;

        auto place = placeBeside(other.centre, line.centre, direction);
        auto distance = std::abs(place.across);

        if (std::abs(place.along) > largestShift || distance < narrowestLane
            || distance > widestLane)
            continue;

        auto& side = place.across < 0.f ? sides.left : sides.right;

        if (isBetweenLanes(other))
            side = place.across * 0.5f;
        else if (distance < widestCycleway)
            side = 0.f;
    }

    return sides;
}

void addPaintedGuide(eacp::Vector<LaneGuide>& guides,
                     const RoadMarking& marking,
                     float shiftToTheRight,
                     int use,
                     float headStart)
{
    auto direction = World::localZAxis(marking.yaw);
    auto half = marking.length * 0.5f;

    guides.add({.start = {marking.centre.x - direction.z * shiftToTheRight
                              - direction.x * half,
                          marking.centre.z + direction.x * shiftToTheRight
                              - direction.z * half},
                .unitDirection = direction,
                .length = marking.length,
                .isPainted = true,
                .use = use,
                .headStart = headStart});
}

void addLaneMarking(eacp::Vector<LaneGuide>& guides,
                    const RoadMarking& marking,
                    const eacp::Vector<RoadMarking>& markings)
{
    if (marking.length < shortestLaneMarking)
        return;

    if (marking.type == MarkingType::BusLane)
        addPaintedGuide(guides, marking, 0.f, LaneCell::mostUse, 3.12f);

    if (!isBetweenLanes(marking))
        return;

    constexpr auto headStart = 2.54f;
    auto isYellow = marking.type == MarkingType::DoubleYellowLine;
    auto [left, right] = lanesBeside(marking, markings);

    if (left != 0.f)
        addPaintedGuide(guides, marking, left, isYellow ? 6 : 5, headStart);

    if (right != 0.f)
        addPaintedGuide(guides, marking, right, isYellow ? 5 : 6, headStart);
}

// The guide that a cell follows so far. The lowest score wins.
struct GuidedCell
{
    float score = laneGuideReach * laneGuideReach;
    LaneCell lane;
    bool isUsed = false;
};

class LaneField
{
public:
    explicit LaneField(const World::PavementSurvey& survey)
        : columns((survey.columns - 1) * Render::laneCellsPerBlock)
        , rows((survey.rows - 1) * Render::laneCellsPerBlock)
        , origin(survey.origin)
        , patchesPerRow(columns / cellsPerPatch + 1)
        , patches(patchesPerRow * (rows / cellsPerPatch + 1))
    {
    }

    void add(const LaneGuide& guide)
    {
        auto reach = guide.isPainted ? reachPastPaint + 3.f : 4.f;
        auto end = PointXZ {guide.start.x + guide.unitDirection.x * guide.length,
                            guide.start.z + guide.unitDirection.z * guide.length};

        auto firstX = cellOf(std::min(guide.start.x, end.x) - reach - origin.x);
        auto lastX = cellOf(std::max(guide.start.x, end.x) + reach - origin.x);
        auto firstZ = cellOf(std::min(guide.start.z, end.z) - reach - origin.z);
        auto lastZ = cellOf(std::max(guide.start.z, end.z) + reach - origin.z);

        for (auto z = std::max(firstZ, 0); z <= std::min(lastZ, rows - 1); ++z)
            for (auto x = std::max(firstX, 0); x <= std::min(lastX, columns - 1);
                 ++x)
                consider(guide, x, z);
    }

    void writeInto(Render::RoadWearMap& map) const
    {
        for (auto index = 0; index < patches.size(); ++index)
        {
            auto firstX = index % patchesPerRow * cellsPerPatch;
            auto firstZ = index / patchesPerRow * cellsPerPatch;
            auto& patch = patches[index];

            for (auto cell = 0; cell < patch.size(); ++cell)
                if (patch[cell].isUsed)
                    map.setLane(firstX + cell % cellsPerPatch,
                                firstZ + cell / cellsPerPatch,
                                patch[cell].lane);
        }
    }

private:
    static constexpr auto cellsPerPatch = 16;

    static int cellOf(float metres)
    {
        return (int) std::floor(metres / laneCellSize);
    }

    GuidedCell& cellAt(int x, int z)
    {
        auto& patch = patches[z / cellsPerPatch * patchesPerRow + x / cellsPerPatch];

        if (patch.empty())
            patch.resize(cellsPerPatch * cellsPerPatch);

        return patch[z % cellsPerPatch * cellsPerPatch + x % cellsPerPatch];
    }

    void consider(const LaneGuide& guide, int x, int z)
    {
        auto middle = PointXZ {origin.x + ((float) x + 0.5f) * laneCellSize,
                               origin.z + ((float) z + 0.5f) * laneCellSize};
        auto place = placeBeside(middle, guide.start, guide.unitDirection);
        auto widest = guide.isPainted ? paintedGuideReach : laneGuideReach;

        if (std::abs(place.across) > widest)
            return;

        auto beyond = std::max({0.f, -place.along, place.along - guide.length});
        auto score = place.across * place.across;
        auto use = 0;

        if (guide.isPainted)
        {
            constexpr auto fadesAfter = 4.82f;
            constexpr auto scoresAfter = 5.4f;

            if (beyond >= reachPastPaint + 1.f)
                return;

            auto late = std::max(0.f, beyond - scoresAfter);
            auto faded = std::max(0.f, beyond - fadesAfter) * 1.38f;
            score += 0.16f * late * late - guide.headStart;
            use = (int) std::lround((float) guide.use - faded);

            if (use < 1)
                return;
        }
        else
        {
            score += 1.9f * beyond * beyond;
            use = guide.use - (int) std::lround(2.18f * beyond * beyond);
        }

        if (score >= laneGuideReach * laneGuideReach)
            return;

        if (auto& cell = cellAt(x, z); score < cell.score)
            cell = {
                score,
                LaneCell::passing(
                    guide.unitDirection.x, guide.unitDirection.z, place.across, use),
                use > 0};
    }

    int columns = 0;
    int rows = 0;
    PointXZ origin;

    // Square, and empty where no guide comes near.
    int patchesPerRow = 0;
    eacp::Vector<eacp::Vector<GuidedCell>> patches;
};
} // namespace

eacp::Vector<LaneGuide> laneGuidesOf(const World::Tile& tile)
{
    auto guides = eacp::Vector<LaneGuide> {};

    for (auto& lane: tile.trafficLanes)
        addTrafficLane(guides, lane);

    for (auto& marking: tile.roadMarkings)
        addLaneMarking(guides, marking, tile.roadMarkings);

    return guides;
}

Render::RoadWearMap roadWearMapOf(const eacp::Vector<LaneGuide>& guides,
                                  const World::PavementSurvey& survey)
{
    auto map = Render::RoadWearMap {
        survey.columns, survey.rows, {survey.origin.x, survey.origin.z}};

    for (auto row = 0; row < survey.rows; ++row)
        for (auto column = 0; column < survey.columns; ++column)
            map.setAgeAndWear(column, row, survey.at(column, row));

    auto field = LaneField {survey};

    for (auto painted: {false, true})
        for (auto& guide: guides)
            if (guide.isPainted == painted)
                field.add(guide);

    field.writeInto(map);
    return map;
}
} // namespace blendiny::City
