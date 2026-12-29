#include <blendiny/City/LaneGuides.h>
#include <blendiny/World/Angles.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <cmath>
#include <optional>

namespace LaneGuidesTests
{
using namespace nano;
using namespace blendiny;
using City::LaneGuide;
using World::PointXZ;

constexpr auto pointsPerSide = 33;

// 320 m from the origin along x and along z.
World::PavementSurvey smallSurvey()
{
    auto survey = World::PavementSurvey {};
    survey.columns = pointsPerSide;
    survey.rows = pointsPerSide;
    survey.ageAndWear.resize(pointsPerSide * pointsPerSide,
                             World::PavementSurvey::unsurveyed);
    return survey;
}

struct ReadLane
{
    PointXZ direction;
    float across = 0.f;
    int use = 0;
};

// As the shader reads it.
std::optional<ReadLane> laneInCell(const Render::RoadWearMap& map, int x, int z)
{
    auto* point = &map.points[(z / 4 * map.columns + x / 4) * 4];
    auto block = point[0] + point[1] * 256 + point[2] * 65536;
    auto& texel = map.cells[block * 16 + z % 4 * 4 + x % 4].texel;
    auto use = texel[3] % 8;

    if (use == 0)
        return std::nullopt;

    return ReadLane {
        {((float) texel[0] - 128.f) / 127.f, ((float) texel[1] - 128.f) / 127.f},
        ((float) (texel[2] * 32 + texel[3] / 8) - 4096.f) / 1024.f,
        use};
}

World::Tile tileWithLane(PointXZ start, PointXZ end)
{
    auto tile = World::Tile {};
    auto lane = World::TrafficLane {};
    lane.id = 1;
    lane.path = {start, end};
    tile.trafficLanes.add(lane);
    return tile;
}

World::RoadMarking lineAt(PointXZ centre, float bearing, World::MarkingType type)
{
    return {.type = type,
            .centre = centre,
            .yaw = World::yawFromBearing(bearing),
            .length = 60.f,
            .width = 0.1f};
}

float distanceAcross(PointXZ place, const LaneGuide& guide)
{
    return (place.z - guide.start.z) * guide.unitDirection.x
           - (place.x - guide.start.x) * guide.unitDirection.z;
}

bool isNear(float value, float expected, float tolerance = 0.002f)
{
    return std::abs(value - expected) < tolerance;
}

auto tCells = test("LaneGuides/cellsKnowTheLanesDirectionAndCentre") = []
{
    // Across the edge between two tiles at x = 160.
    constexpr auto start = PointXZ {120.f, 90.f};
    constexpr auto end = PointXZ {200.f, 150.f};
    auto guides = City::laneGuidesOf(tileWithLane(start, end));
    check(guides.size() == 1);

    auto map = City::roadWearMapOf(guides, smallSurvey());
    auto numGuided = 0;

    for (auto z = 0; z < 128; ++z)
        for (auto x = 0; x < 128; ++x)
        {
            auto middle =
                PointXZ {((float) x + 0.5f) * 2.5f, ((float) z + 0.5f) * 2.5f};
            auto across = distanceAcross(middle, guides[0]);
            auto along = (middle.x - start.x) * 0.8f + (middle.z - start.z) * 0.6f;
            auto lane = laneInCell(map, x, z);
            auto isBeside = along > 0.f && along < 100.f;

            if (isBeside)
                check(lane.has_value() == (std::abs(across) <= 3.86f));

            if (!lane)
                continue;

            ++numGuided;
            check(isNear(lane->direction.x, 0.8f, 0.005f));
            check(isNear(lane->direction.z, 0.6f, 0.005f));
            check(isNear(lane->across, across));
            check(!isBeside || lane->use == 7);
        }

    check(numGuided > 100);
};

auto tDashes = test("LaneGuides/dashesHaveALaneOnBothSides") = []
{
    constexpr auto bearing = 0.3f;
    auto tile = World::Tile {};
    tile.roadMarkings.add(
        lineAt({100.f, 100.f}, bearing, World::MarkingType::DashedLine));

    auto guides = City::laneGuidesOf(tile);
    check(guides.size() == 2);
    check(isNear(distanceAcross({100.f, 100.f}, guides[0]), 1.562f));
    check(isNear(distanceAcross({100.f, 100.f}, guides[1]), -1.562f));

    for (auto& guide: guides)
    {
        check(guide.isPainted);
        check(isNear(guide.unitDirection.x, std::sin(bearing)));
        check(isNear(guide.unitDirection.z, -std::cos(bearing)));
    }
};

auto tBetween = test("LaneGuides/lanesLieHalfwayBetweenTwoLines") = []
{
    auto tile = World::Tile {};
    tile.roadMarkings.add(
        lineAt({100.f, 100.f}, 0.f, World::MarkingType::DashedLine));
    tile.roadMarkings.add(
        lineAt({103.4f, 100.5f}, 0.f, World::MarkingType::DashedLine));

    auto guides = City::laneGuidesOf(tile);
    check(guides.size() == 4);
    check(isNear(guides[1].start.x, 101.7f));
    check(isNear(guides[2].start.x, 101.7f));
};

auto tPaintWins = test("LaneGuides/paintedLanesWinOverTheStreetsOneLine") = []
{
    auto tile = tileWithLane({100.f, 200.f}, {100.f, 20.f});
    tile.roadMarkings.add(
        lineAt({100.f, 100.f}, 0.f, World::MarkingType::DashedLine));

    auto map = City::roadWearMapOf(City::laneGuidesOf(tile), smallSurvey());
    auto beside = laneInCell(map, 40, 40);
    auto pastThePaint = laneInCell(map, 40, 72);

    // Both cells' middles lie at x = 101.25.
    check(beside.has_value());
    check(isNear(beside->across, 101.25f - 101.562f));
    check(pastThePaint.has_value());
    check(isNear(pastThePaint->across, 1.25f));
};

auto tCity = test("LaneGuides/wholeCityFitsIn16Megabytes") = []
{
    auto guides = eacp::Vector<LaneGuide> {};

    for (auto& tile: World::TileArchive::embedded().loadAll())
        for (auto& guide: City::laneGuidesOf(tile))
            guides.add(guide);

    auto map = City::roadWearMapOf(guides, World::PavementSurvey::embedded());
    check(map.gpuBytes() < 16'000'000);
    check(map.cells.size() / 16 > 10'000);
};
} // namespace LaneGuidesTests
