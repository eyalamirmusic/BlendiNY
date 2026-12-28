// Ported from Manhattan's crossing.js and districts/sohoStreet.js, Copyright (c)
// 2026 Blendi, under the MIT License. See THIRD_PARTY.md.

#include "SohoMarkings.h"

#include "Angles.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace blendiny::World
{
namespace
{
constexpr auto uptown = halfTurn;
constexpr auto downtown = 0.f;
constexpr auto eastward = quarterTurn;
constexpr auto westward = -quarterTurn;

constexpr auto princeStreet = -315.f;
constexpr auto springStreet = -154.f;
constexpr auto broomeStreet = 10.f;
constexpr auto grandStreet = 135.f;

constexpr auto westBroadway = -150.f;
constexpr auto woosterStreet = -75.f;
constexpr auto greeneStreet = 0.f;
constexpr auto broadway = 160.f;

struct Crossing
{
    float halfAvenueRoad() const
    {
        return avenue.halfWidth - Soho::northSouthPavementWidth;
    }

    float halfStreetRoad() const
    {
        return street.halfWidth - Soho::eastWestPavementWidth;
    }

    SohoStreet avenue;
    SohoStreet street;
};

class MarkingBuilder
{
public:
    explicit MarkingBuilder(const Soho& sohoToMark)
        : soho(sohoToMark)
    {
        for (auto& avenue: soho.northSouthStreets)
            for (auto& street: soho.eastWestStreets)
            {
                addCrosswalks({avenue, street});
                addStopLines({avenue, street});
            }

        addAvenueLines();
        addBusLane();
        addSharedLanes();
        addBoxJunction();
        addStreetLines();
        addCycleLane(grandStreet, eastward);
        addCycleLane(princeStreet, westward);
    }

    eacp::Vector<RoadMarking> markings;

private:
    struct Bars
    {
        int count = 0;
        float width = 0.f;

        // Between the centres of two bars.
        float spacing = 0.f;
    };

    static Bars barsAcross(float halfRoad)
    {
        constexpr auto barWidth = 0.55f;
        constexpr auto clearOfKerbs = 0.18f;

        auto count = halfRoad > 8.f   ? 15
                     : halfRoad > 6.f ? 11
                     : halfRoad > 5.f ? 9
                                      : 7;
        return {count, barWidth, (2.f * halfRoad - clearOfKerbs) / (float) count};
    }

    void addCrosswalks(const Crossing& crossing)
    {
        constexpr auto barLength = 2.99f;
        constexpr auto metresFromCrossing = 1.795f;

        auto& [avenue, street] = crossing;
        auto acrossAvenue = barsAcross(crossing.halfAvenueRoad());
        auto acrossStreet = barsAcross(crossing.halfStreetRoad());
        auto alongAvenue = crossing.halfStreetRoad() + metresFromCrossing;
        auto alongStreet = crossing.halfAvenueRoad() + metresFromCrossing;

        for (auto side: {-1.f, 1.f})
        {
            // Wooster Street is bare stone there.
            auto isStone = avenue.centre == woosterStreet
                           && street.centre == princeStreet && side > 0.f;

            if (!isStone)
                forEachBar(acrossAvenue,
                           [&](float across)
                           {
                               addStroke({avenue.centre + across,
                                          street.centre + side * alongAvenue},
                                         downtown,
                                         barLength,
                                         acrossAvenue.width);
                           });

            // A building's corner stands on the first bar there.
            auto losesFirstBar = avenue.centre == broadway
                                 && street.centre == grandStreet && side > 0.f;

            forEachBar(acrossStreet,
                       [&](float across)
                       {
                           auto isFirst = across < -crossing.halfStreetRoad() + 1.f;

                           if (losesFirstBar && isFirst)
                               return;

                           addStroke({avenue.centre + side * alongStreet,
                                      street.centre + across},
                                     eastward,
                                     barLength,
                                     acrossStreet.width);
                       });
        }
    }

    template <typename Submit>
    static void forEachBar(const Bars& bars, const Submit& submit)
    {
        for (auto bar = 0; bar < bars.count; ++bar)
            submit(((float) bar - (float) (bars.count - 1) / 2.f) * bars.spacing);
    }

    void addStopLines(const Crossing& crossing)
    {
        constexpr auto fromAvenueRoad = 4.679f;
        constexpr auto fromStreetRoad = 4.627f;

        auto& [avenue, street] = crossing;
        auto halfAvenue = crossing.halfAvenueRoad();
        auto halfStreet = crossing.halfStreetRoad();
        auto isTwoWay = avenue.centre == westBroadway;

        for (auto side: {-1.f, 1.f})
        {
            auto isApproach =
                isTwoWay || (side > 0.f) == (avenue.centre == greeneStreet);

            if (!isApproach)
                continue;

            auto across = isTwoWay ? side * halfAvenue / 2.f : 0.f;
            auto width = isTwoWay ? halfAvenue - 0.19f : 2.f * halfAvenue - 0.58f;

            addStopLine({avenue.centre + across,
                         street.centre + side * (halfStreet + fromStreetRoad)},
                        side > 0.f ? uptown : downtown,
                        width);
        }

        auto side = isEastbound(street) ? -1.f : 1.f;
        addStopLine(
            {avenue.centre + side * (halfAvenue + fromAvenueRoad), street.centre},
            side > 0.f ? westward : eastward,
            2.f * halfStreet - 0.63f);
    }

    static bool isEastbound(const SohoStreet& street)
    {
        return street.centre != princeStreet && street.centre != broomeStreet;
    }

    bool isInsideDistrict(PointXZ point) const
    {
        auto isWithin = [](const eacp::Vector<SohoStreet>& streets, float position)
        {
            auto& first = streets.front();
            auto& last = streets.back();
            return position > first.centre - first.halfWidth
                   && position < last.centre + last.halfWidth;
        };

        return isWithin(soho.northSouthStreets, point.x)
               && isWithin(soho.eastWestStreets, point.z);
    }

    // Outside the district the kerbs are the archive's and bend, so the line is one
    // that gets fitted between them.
    void addStopLine(PointXZ middle, float yaw, float width)
    {
        constexpr auto thickness = 0.37f;
        constexpr auto drawnBeforeRecord = 0.1098f;

        if (isInsideDistrict(middle))
        {
            addStroke(middle, yaw, thickness, width);
            return;
        }

        auto ahead = localZAxis(yaw);
        markings.add({.type = MarkingType::StopBar,
                      .centre = {middle.x + ahead.x * drawnBeforeRecord,
                                 middle.z + ahead.z * drawnBeforeRecord},
                      .yaw = yaw,
                      .length = thickness,
                      .width = width});
    }

    void addStroke(PointXZ middle, float yaw, float length, float width)
    {
        markings.add({.type = MarkingType::SolidLine,
                      .centre = middle,
                      .yaw = yaw,
                      .length = length,
                      .width = width});
    }

    void addLine(PointXZ from, PointXZ to, float width)
    {
        auto x = to.x - from.x;
        auto z = to.z - from.z;
        addStroke({(from.x + to.x) / 2.f, (from.z + to.z) / 2.f},
                  std::atan2(x, z),
                  std::hypot(x, z),
                  width);
    }

    static constexpr auto clearOfStopLines = 2.04f;

    // The road between two crossings, `clearance` short of the building lines there.
    template <typename Submit>
    static void forEachBlock(const eacp::Vector<SohoStreet>& crossed,
                             float clearance,
                             const Submit& submit)
    {
        for (auto index = 1; index < crossed.size(); ++index)
        {
            auto& before = crossed[index - 1];
            auto& after = crossed[index];
            auto start = before.centre + before.halfWidth + clearance;
            auto end = after.centre - after.halfWidth - clearance;
            submit((start + end) / 2.f, end - start);
        }
    }

    // Lanes end to end, each of which gets one symbol in its middle.
    struct LaneRow
    {
        template <typename Submit>
        void forEachLane(const Submit& submit) const
        {
            auto length = (end - start) / (float) count;

            for (auto lane = 0; lane < count; ++lane)
                submit(start + ((float) lane + 0.5f) * length, length);
        }

        float start = 0.f;
        float end = 0.f;
        int count = 0;
    };

    void addAvenueLines()
    {
        constexpr auto dashWidth = 0.11f;
        constexpr auto doubleLineWidth = 0.38f;

        forEachBlock(soho.eastWestStreets,
                     clearOfStopLines,
                     [&](float middle, float length)
                     {
                         // A stroke has to stay within reach of its centre.
                         for (auto half: {-0.25f, 0.25f})
                             markings.add(
                                 {.type = MarkingType::DoubleYellowLine,
                                  .centre = {westBroadway, middle + half * length},
                                  .length = length / 2.f,
                                  .width = doubleLineWidth});

                         for (auto x: {westBroadway - 3.465f,
                                       westBroadway + 3.465f,
                                       broadway,
                                       broadway + 3.17f})
                             markings.add({.type = MarkingType::DashedLine,
                                           .centre = {x, middle},
                                           .length = length,
                                           .width = dashWidth});
                     });
    }

    void addBusLane()
    {
        constexpr auto middleOfLane = 155.245f;
        constexpr auto laneWidth = 3.3f;

        for (auto& row: {LaneRow {-305.6f, -164.61f, 4},
                         LaneRow {-144.62f, -1.63f, 4},
                         LaneRow {20.34f, 116.66f, 3}})
            row.forEachLane(
                [&](float middle, float length)
                {
                    markings.add({.type = MarkingType::BusLane,
                                  .centre = {middleOfLane, middle},
                                  .yaw = downtown,
                                  .length = length,
                                  .width = laneWidth});
                });
    }

    void addSharedLanes()
    {
        constexpr auto lengthInCrossing = 8.f;

        for (auto& row: {LaneRow {-305.72f, -164.52f, 6},
                         LaneRow {-143.57f, -1.87f, 6},
                         LaneRow {20.86f, 124.11f, 4}})
            row.forEachLane([&](float middle, float length)
                            { addSharedLanePair(middle, length); });

        for (auto& street: soho.eastWestStreets)
            addSharedLanePair(street.centre, lengthInCrossing);
    }

    void addSharedLanePair(float middle, float length)
    {
        constexpr auto fromMiddleOfRoad = 3.89f;
        constexpr auto width = 1.18f;

        for (auto side: {-1.f, 1.f})
            markings.add({.type = MarkingType::SharedLane,
                          .centre = {westBroadway + side * fromMiddleOfRoad, middle},
                          .yaw = side < 0.f ? downtown : uptown,
                          .length = length,
                          .width = width});
    }

    void addBoxJunction()
    {
        constexpr auto halfSizeX = 8.635f;
        constexpr auto halfSizeZ = 6.56f;
        constexpr auto cornerOverlap = 0.1f;
        constexpr auto borderWidth = 0.253f;
        constexpr auto diagonalWidth = 0.232f;

        auto pointAt = [](float x, float z)
        { return PointXZ {broadway + x, broomeStreet + z}; };

        for (auto side: {-1.f, 1.f})
        {
            constexpr auto sideReach = halfSizeZ + cornerOverlap;

            addLine(pointAt(side * halfSizeX, -sideReach),
                    pointAt(side * halfSizeX, sideReach),
                    borderWidth);
            addLine(pointAt(-halfSizeX, side * halfSizeZ),
                    pointAt(halfSizeX, side * halfSizeZ),
                    borderWidth);
            addLine(pointAt(-halfSizeX, -side * halfSizeZ),
                    pointAt(halfSizeX, side * halfSizeZ),
                    diagonalWidth);
        }
    }

    // On the right of Prince Street's traffic and of Grand Street's, beside the
    // parked cars.
    void addCycleLane(float street, float yaw)
    {
        constexpr auto fromMiddleOfRoad = 4.38f;
        constexpr auto laneWidth = 1.824f;
        constexpr auto clearOfCrosswalk = 0.13f;
        constexpr auto lanesPerBlock = 3;

        auto right = yaw == eastward ? 1.f : -1.f;
        auto middleOfLane = street + right * fromMiddleOfRoad;

        forEachBlock(
            soho.northSouthStreets,
            clearOfCrosswalk,
            [&](float middle, float length)
            {
                auto start = middle - length / 2.f;
                auto end = middle + length / 2.f;

                LaneRow {start, end, lanesPerBlock}.forEachLane(
                    [&](float middleOfPart, float lengthOfPart)
                    {
                        markings.add({.type = MarkingType::GreenBikeLane,
                                      .centre = {middleOfPart, middleOfLane},
                                      .yaw = yaw,
                                      .length = lengthOfPart,
                                      .width = laneWidth});
                    });

                // Bicycle stands are there instead.
                auto hasBufferBars = street != grandStreet || end < broadway - 40.f;

                if (hasBufferBars)
                    addBufferBars({start - clearOfCrosswalk, end + clearOfCrosswalk},
                                  middleOfLane,
                                  right);
            });
    }

    struct BlockEnds
    {
        float west = 0.f;
        float east = 0.f;
    };

    // Slanted, between the lane and the driving lane at the ends of the parking.
    void addBufferBars(BlockEnds block, float middleOfLane, float right)
    {
        constexpr auto barsPerEnd = 3;
        constexpr auto firstFromEnd = 2.63f;
        constexpr auto spacing = 1.18f;
        constexpr auto slant = 0.998f;
        constexpr auto nearEdge = 1.14f;
        constexpr auto farEdge = 2.705f;
        constexpr auto width = 0.107f;

        for (auto bar = 0; bar < barsPerEnd; ++bar)
        {
            auto fromEnd = firstFromEnd + (float) bar * spacing;

            for (auto x: {block.west + fromEnd, block.east - fromEnd})
                addLine({x, middleOfLane - right * nearEdge},
                        {x - right * slant, middleOfLane - right * farEdge},
                        width);
        }
    }

    void addStreetLines()
    {
        constexpr auto dashWidth = 0.113f;
        constexpr auto cycleLane = springStreet - 2.717f;
        constexpr auto cycleLaneWidth = 1.744f;
        constexpr auto openEnd = 5.46f;

        forEachBlock(soho.northSouthStreets,
                     clearOfStopLines,
                     [&](float middle, float length)
                     {
                         for (auto side: {-1.f, 1.f})
                             addShortDashes(
                                 middle + side * length / 2.f, -side, cycleLane);

                         markings.add({.type = MarkingType::DashedLine,
                                       .centre = {middle, broomeStreet},
                                       .yaw = eastward,
                                       .length = length,
                                       .width = dashWidth});
                         markings.add({.type = MarkingType::BikeLane,
                                       .centre = {middle, cycleLane},
                                       .yaw = eastward,
                                       .length = length - 2.f * openEnd,
                                       .width = cycleLaneWidth});
                     });
    }

    // Where vehicles may cross a cycle lane, from `end` inwards.
    void addShortDashes(float end, float inwards, float middleOfLane)
    {
        constexpr auto dashesPerRail = 3;
        constexpr auto spacing = 1.787f;
        constexpr auto length = 1.19f;
        constexpr auto width = 0.117f;
        constexpr auto railFromMiddle = 0.807f;

        for (auto dash = 0; dash < dashesPerRail; ++dash)
            for (auto rail: {-railFromMiddle, railFromMiddle})
                addStroke({end + inwards * ((float) dash + 0.5f) * spacing,
                           middleOfLane + rail},
                          eastward,
                          length,
                          width);
    }

    const Soho& soho;
};

struct ReplacedMarking
{
    MarkingType type = MarkingType::Crosswalk;
    PointXZ centre;
};

// Where the archive's kerbs were before SoHo's streets were straightened.
constexpr auto replacedMarkings =
    std::array {ReplacedMarking {MarkingType::Crosswalk, {160.85f, 147.35f}},
                ReplacedMarking {MarkingType::StopBar, {-151.63f, -325.42f}},
                ReplacedMarking {MarkingType::StopBar, {-149.3f, 145.89f}}};

bool isReplaced(const RoadMarking& marking)
{
    return std::ranges::any_of(
        replacedMarkings,
        [&](const ReplacedMarking& replaced)
        {
            return marking.type == replaced.type
                   && std::hypot(marking.centre.x - replaced.centre.x,
                                 marking.centre.z - replaced.centre.z)
                          < 0.01f;
        });
}
} // namespace

SohoMarkings::SohoMarkings(const Soho& soho)
    : markings(MarkingBuilder {soho}.markings)
{
}

void SohoMarkings::addTo(Tile& tile) const
{
    constexpr auto size = (float) TileKey::sizeInMetres;

    tile.roadMarkings.eraseIf(isReplaced);

    for (auto& marking: markings)
    {
        auto key = TileKey {(int) std::floor(marking.centre.x / size),
                            (int) std::floor(marking.centre.z / size)};

        if (key == tile.key)
            tile.roadMarkings.add(marking);
    }
}
} // namespace blendiny::World
