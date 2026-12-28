#include <blendiny/Shapes/SohoBuildings.h>
#include <blendiny/Surroundings/CitySurroundings.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Maths/Constants.h>
#include <eacp/Core/Utils/Time.h>

#include <NanoTest/NanoTest.h>

#include <cmath>
#include <utility>

using namespace nano;

namespace CitySurroundingsTests
{
using namespace blendiny;
using namespace blendiny::Surroundings;
using eacp::Maths::nearlyEqual;
using eacp::Maths::pi;
using World::PointXZ;
using World::Surface;

using Tiles = eacp::Vector<World::Tile>;
using Buildings = eacp::Vector<World::Building>;

constexpr auto earHeight = 1.655f;

// Keeps what the surroundings refer to, so it cannot move.
struct City
{
    explicit City(Tiles tilesToUse,
                  World::Soho sohoToUse = {},
                  Buildings untiledToUse = {})
        : tiles(std::move(tilesToUse))
        , soho(std::move(sohoToUse))
        , untiled(std::move(untiledToUse))
    {
    }

    City(const City&) = delete;
    City& operator=(const City&) = delete;

    Sound::Listener listenerAt(PointXZ point, float yaw, float height) const
    {
        auto ears =
            eacp::Maths::Vec3 {point.x, terrain.heightAt(point) + height, point.z};

        auto listener = Sound::Listener {};
        listener.update({.body = ears, .camera = ears, .yaw = yaw});
        return listener;
    }

    Sound::SoundInputs
        heardAt(PointXZ point, float yaw = 0.f, Sound::SoundInputs inputs = {}) const
    {
        inputs.yaw = yaw;
        auto height = inputs.flyingHeight.value_or(earHeight);
        surroundings.describe(inputs, listenerAt(point, yaw, height), point);
        return inputs;
    }

    Tiles tiles;
    World::Soho soho;
    Buildings untiled;
    World::Terrain terrain = World::Terrain::embedded();
    Movement::GroundLevels ground {tiles};
    Movement::Footprints footprints {tiles, untiled};
    CitySurroundings surroundings {
        {ground, footprints, terrain, soho, tiles, untiled}};
};

const City& wholeCity()
{
    static const auto soho = World::Soho::embedded();
    static const auto city =
        City {World::TileArchive::embedded().loadAll(),
              soho,
              Shapes::sohoBuildings(soho, World::CityPlan::embedded())};

    return city;
}

World::Ring rectangle(PointXZ lowest, PointXZ highest)
{
    return {lowest, {highest.x, lowest.z}, highest, {lowest.x, highest.z}};
}

World::Building buildingAt(PointXZ lowest, PointXZ highest)
{
    auto building = World::Building {};
    building.bin = 1;
    building.height = 5.f;
    building.outline = rectangle(lowest, highest);
    return building;
}

World::GroundLayer layerOf(Surface surface, PointXZ lowest, PointXZ highest)
{
    auto layer = World::GroundLayer {};
    layer.surface = (int) surface;
    layer.points = rectangle(lowest, highest);
    layer.triangleIndices = {0, 1, 2, 0, 2, 3};
    return layer;
}

// The middle of a tile well inland, for building small scenes around.
constexpr auto sceneKey = World::TileKey {-7, -36};
constexpr auto sceneMiddle = PointXZ {-1040.f, -5680.f};

PointXZ inScene(float x, float z)
{
    return {sceneMiddle.x + x, sceneMiddle.z + z};
}

World::Tile emptyScene()
{
    auto tile = World::Tile {};
    tile.key = sceneKey;
    return tile;
}

World::Tile sceneWithTree(PointXZ position)
{
    auto tile = emptyScene();
    auto tree = World::Tree {};
    tree.position = position;
    tree.trunkDiameter = 0.4f;
    tile.trees.add(tree);
    return tile;
}

void checkPansFollow(const City& city, PointXZ point, PointXZ towardsWater)
{
    for (auto degrees = 0; degrees < 360; degrees += 30)
    {
        auto yaw = (float) degrees * pi / 180.f;
        auto heard = city.heardAt(point, yaw);
        auto toTheRight =
            towardsWater.x * std::cos(yaw) + towardsWater.z * std::sin(yaw);

        check(heard.waterPan.has_value());

        if (!heard.waterPan)
            continue;

        if (std::abs(toTheRight) < 0.01f)
            check(std::abs(*heard.waterPan) < 0.02f);
        else
            check(*heard.waterPan * toTheRight > 0.f);
    }
}

constexpr auto sheepMeadow = PointXZ {-1180.f, -5700.f};
constexpr auto madisonAvenueInMidtown = PointXZ {-237.f, -3870.f};
constexpr auto eastRiverside = PointXZ {800.f, 1890.f};
constexpr auto hudsonRiverside = PointXZ {-2579.f, -6120.f};

auto tPark = test("Surroundings/centralParkIsGreenAndMidtownIsNot") = []
{
    auto park = wholeCity().heardAt(sheepMeadow);
    check(park.park > 0.9f);
    check(park.facades < 0.05f);

    auto midtown = wholeCity().heardAt(madisonAvenueInMidtown);
    check(midtown.park < 0.1f);
    check(midtown.facades > 0.3f);

    check(Sound::mixAmbience(park).leaves.gain
          > 5.f * Sound::mixAmbience(midtown).leaves.gain);
    check(Sound::mixAmbience(park).streetGain
          < 0.5f * Sound::mixAmbience(midtown).streetGain);
};

auto tEastRiver = test("Surroundings/theEastRiverLiesToTheEast") = []
{
    auto heard = wholeCity().heardAt(eastRiverside);
    check(heard.water > 0.6f);
    check(heard.nearRiver);
    checkPansFollow(wholeCity(), eastRiverside, {1.f, 0.f});

    auto inland = wholeCity().heardAt(madisonAvenueInMidtown);
    check(inland.water == 0.f);
    check(!inland.nearRiver);
    check(!inland.waterPan);
};

auto tHudson = test("Surroundings/theHudsonLiesToTheWest") = []
{
    auto heard = wholeCity().heardAt(hudsonRiverside);
    check(heard.water > 0.6f);
    check(heard.nearRiver);
    checkPansFollow(wholeCity(), hudsonRiverside, {-1.f, 0.f});
};

auto tPond = test("Surroundings/aPondIsWaterButNoRiver") = []
{
    auto tile = emptyScene();
    tile.ground.add(layerOf(Surface::Park, {0.f, 0.f}, {160.f, 160.f}));
    tile.ground.add(layerOf(Surface::Water, {20.f, 0.f}, {70.f, 160.f}));
    auto city = City {{tile}};

    auto beside = city.heardAt(inScene(0.f, 0.f));
    check(beside.water == 0.647f);
    check(beside.park == 1.f);
    check(!beside.nearRiver);
    checkPansFollow(city, inScene(0.f, 0.f), {-1.f, 0.f});

    check(beside.waterPan
          && nearlyEqual(*beside.waterPan, -0.86f * 20.f / std::hypot(20.f, 4.f)));

    auto over = city.heardAt(inScene(-40.f, 0.f));
    check(over.water == 0.876f);
    check(!over.waterPan);

    check(city.heardAt(inScene(40.f, 0.f)).water == 0.f);
};

auto tNarrowStreet = test("Surroundings/aNarrowStreetReflectsMoreThanAnAvenue") = []
{
    constexpr auto waterStreet = PointXZ {640.f, 1838.f};
    constexpr auto mouthOfPineStreet = PointXZ {620.f, 1836.f};
    constexpr auto pineStreet = PointXZ {600.f, 1834.f};

    auto avenue = wholeCity().heardAt(waterStreet);
    auto mouth = wholeCity().heardAt(mouthOfPineStreet);
    auto narrow = wholeCity().heardAt(pineStreet);

    check(mouth.facades > avenue.facades + 0.1f);
    check(narrow.facades > mouth.facades + 0.1f);

    auto avenueMix = Sound::mixAmbience(avenue);
    auto narrowMix = Sound::mixAmbience(narrow);

    check(narrowMix.earlyReflection > 1.5f * avenueMix.earlyReflection);
    check(narrowMix.lateReflection > 1.5f * avenueMix.lateReflection);
};

auto tSoho = test("Surroundings/sohoHasWallsButNoPark") = []
{
    auto& city = wholeCity();
    auto street = city.soho.northSouthStreets[1].centre;
    auto& crossings = city.soho.eastWestStreets;
    auto betweenCrossings = (crossings[0].centre + crossings[1].centre) * 0.5f;

    auto heard = city.heardAt({street, betweenCrossings});
    check(heard.park == 0.f);
    check(heard.water == 0.f);
    check(heard.facades > 0.3f);
};

auto tFacades = test("Surroundings/facadesMeasureTheGapToTheWalls") = []
{
    auto tile = emptyScene();
    tile.buildings.add(buildingAt(inScene(18.f, -70.f), inScene(30.f, 70.f)));
    auto city = City {{tile}};

    auto straight = 0.5f;
    auto diagonal = 1.f - 0.5f / 0.707f;
    auto expected = (straight + 2.f * diagonal) / 8.f;

    auto facades = city.heardAt(inScene(0.f, 0.f)).facades;
    check(nearlyEqual(facades, expected, 1.e-3f));
    check(city.heardAt(inScene(-30.f, 0.f)).facades == 0.f);
};

auto tHidden = test("Surroundings/noFacadesIndoorsUndergroundOrHighUp") = []
{
    auto tile = emptyScene();
    tile.buildings.add(buildingAt(inScene(10.f, -70.f), inScene(30.f, 70.f)));
    auto city = City {{tile}};

    auto facadesWith = [&](const Sound::SoundInputs& inputs)
    { return city.heardAt(inScene(0.f, 0.f), 0.f, inputs).facades; };

    check(facadesWith({}) > 0.f);
    check(facadesWith({.quiet = 0.9f}) == 0.f);
    check(facadesWith({.underground = 1.f}) == 0.f);
    check(facadesWith({.flyingHeight = 20.f}) == 0.f);
    check(facadesWith({.flyingHeight = 3.f}) > 0.f);

    constexpr auto aboveTheRoof = 8.f;
    check(facadesWith({.flyingHeight = aboveTheRoof}) == 0.f);
};

auto tTrees = test("Surroundings/treesPanUnlessAWallHidesThem") = []
{
    auto tile = sceneWithTree(inScene(10.f, 0.f));
    auto open = City {{tile}};

    check(open.heardAt(inScene(0.f, 0.f), 0.f).treePan > 0.3f);
    check(open.heardAt(inScene(0.f, 0.f), pi).treePan < -0.3f);
    check(std::abs(open.heardAt(inScene(0.f, 0.f), pi / 2.f).treePan) < 0.01f);
    check(open.heardAt(inScene(-20.f, 0.f)).treePan == 0.f);

    tile.buildings.add(buildingAt(inScene(4.f, -5.f), inScene(6.f, 5.f)));
    auto screened = City {{tile}};
    check(screened.heardAt(inScene(0.f, 0.f)).treePan == 0.f);
};

auto tSpeed = test("Surroundings/oneUpdateIsQuick") = []
{
    constexpr auto farAboveTheUsualMilliseconds = 1.0;

    auto& city = wholeCity();
    auto points = eacp::Vector<PointXZ> {};

    for (auto& tile: city.tiles)
        for (auto& street: tile.streets)
            points.add(street.start);

    auto numWithWalls = 0;
    auto stopwatch = eacp::Time::Stopwatch {};

    for (auto point: points)
        numWithWalls += city.heardAt(point).facades > 0.f ? 1 : 0;

    auto milliseconds = stopwatch.elapsedMilliseconds() / points.size();
    check(milliseconds < farAboveTheUsualMilliseconds);
    check(numWithWalls > points.size() / 2);
};
} // namespace CitySurroundingsTests
