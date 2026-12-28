#include <blendiny/Movement/Walker.h>
#include <blendiny/Surroundings/CitySurroundings.h>
#include <blendiny/World/Surface.h>

#include <NanoTest/NanoTest.h>

#include <cmath>
#include <memory>

using namespace nano;

namespace FootstepsTests
{
using namespace blendiny;
using Movement::CollisionWorld;
using Movement::Walker;
using Movement::WalkerInput;
using Sound::Footsteps;
using World::PointXZ;
using World::Surface;

constexpr auto framesPerSecond = 60;

// East of the terrain's grid, where its height is 0.
constexpr auto flatKey = World::TileKey {25, 0};
constexpr auto flatEast = 4000.f;

constexpr auto walking = WalkerInput {.forward = 1.0};
constexpr auto running = WalkerInput {.forward = 1.0, .run = 1.0};

World::Ring rectangle(PointXZ lowest, PointXZ highest)
{
    return {lowest, {highest.x, lowest.z}, highest, {lowest.x, highest.z}};
}

eacp::Vector<World::Tile> tilesPavedWith(Surface surface)
{
    auto layer = World::GroundLayer {};
    layer.surface = (int) surface;
    layer.points = rectangle({0.f, 0.f}, {160.f, 160.f});
    layer.triangleIndices = {0, 1, 2, 0, 2, 3};

    auto tile = World::Tile {};
    tile.key = flatKey;
    tile.ground.add(layer);
    return {tile};
}

struct Heard
{
    int numSteps = 0;
    const Sound::Clip* lastClip = nullptr;
};

// One kind of ground, with a building north of z = 40.
struct Scene
{
    explicit Scene(Surface surface = Surface::Flags)
        : tiles(tilesPavedWith(surface))
    {
    }

    static eacp::Vector<World::Building> northernBuilding()
    {
        auto building = World::Building {};
        building.height = 20.f;
        building.outline =
            rectangle({flatEast + 10.f, 10.f}, {flatEast + 150.f, 40.f});
        return {building};
    }

    Heard hear(const WalkerInput& input, float seconds)
    {
        auto heard = Heard {};

        for (auto frame = 0; frame < std::lround(seconds * framesPerSecond); ++frame)
        {
            walker.update(world, input, 1.0 / framesPerSecond);

            auto walk = Sound::Walk {
                walker.getDistanceWalked(),
                walker.isAirborne(),
                surroundings.underfootAt(walker.getPosition().rounded())};

            if (auto step = steps.advance(1.f / framesPerSecond, walk))
            {
                ++heard.numSteps;
                heard.lastClip = step->clip.get();
            }
        }

        return heard;
    }

    eacp::Vector<World::Tile> tiles;
    eacp::Vector<World::Building> buildings = northernBuilding();
    CollisionWorld world {Movement::GroundLevels {tiles},
                          Movement::Footprints {tiles, buildings},
                          World::Terrain::embedded()};
    World::Soho soho;
    Surroundings::CitySurroundings surroundings {{world.getGround(),
                                                  world.getFootprints(),
                                                  world.getTerrain(),
                                                  soho,
                                                  tiles,
                                                  buildings}};

    std::shared_ptr<const Sound::CityClips> clips =
        std::make_shared<const Sound::CityClips>();
    Sound::WalkingSteps steps {clips, 1};
    Walker walker {world, {flatEast + 80.0, 150.0}};
};

auto tSpacing = test("Footsteps/aWalkerIsHeardEveryStep") = []
{
    // 45 m at 2.25 m/s, less the first frame's, and 88.5 m at 5.9 m/s.
    check(Scene {}.hear(walking, 20.f).numSteps == 62);

    auto run = Scene {}.hear(running, 15.f).numSteps;
    check(run >= 81 && run <= 86);
};

auto tSurfaces = test("Footsteps/everySurfaceHasItsClip") = []
{
    struct Expected
    {
        Surface surface;
        Sound::FootstepClip clip;
    };

    for (auto [surface, clip]: {Expected {Surface::Asphalt, &Footsteps::road},
                                Expected {Surface::Flags, &Footsteps::concrete},
                                Expected {Surface::Land, &Footsteps::concrete},
                                Expected {Surface::Park, &Footsteps::grass},
                                Expected {Surface::Trail, &Footsteps::gravel},
                                Expected {Surface::Stone, &Footsteps::stone},
                                Expected {Surface::Playing, &Footsteps::concrete},
                                Expected {Surface::Turf, &Footsteps::grass},
                                Expected {Surface::Sand, &Footsteps::sand},
                                Expected {Surface::Rail, &Footsteps::concrete},
                                Expected {Surface::Curb, &Footsteps::concrete}})
    {
        auto scene = Scene {surface};
        auto heard = scene.hear(walking, 1.f);
        check(heard.numSteps > 0);
        check(heard.lastClip == &(scene.clips->footsteps.*clip));
    }
};

auto tJump = test("Footsteps/noneDuringAJump") = []
{
    auto scene = Scene {};
    scene.hear(running, 1.f);

    auto jump = running;
    jump.jump = true;
    scene.hear(jump, 1.f / framesPerSecond);
    check(scene.walker.isAirborne());

    auto numFrames = 0;

    while (scene.walker.isAirborne())
    {
        auto heard = scene.hear(running, 1.f / framesPerSecond);
        check(heard.numSteps == 0);
        ++numFrames;
    }

    check(numFrames > framesPerSecond / 2);
    check(scene.hear(running, 1.f).numSteps > 0);
};

auto tWall = test("Footsteps/noneAgainstAWall") = []
{
    auto scene = Scene {};
    scene.walker = Walker {scene.world, {flatEast + 80.0, 45.0}};
    check(scene.hear(running, 2.f).numSteps > 0);
    check(scene.walker.getPosition().z < 41.0);

    check(scene.hear(running, 10.f).numSteps == 0);
    check(scene.hear(walking, 10.f).numSteps == 0);
};
} // namespace FootstepsTests
