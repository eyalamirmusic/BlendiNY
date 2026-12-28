#include "Options.h"

#include <blendiny/Movement/Walker.h>
#include <blendiny/World/Terrain.h>

using namespace eacp;

namespace
{
constexpr auto eyeAboveFeet = (float) blendiny::Movement::Walker::eyeAboveFeet;
constexpr auto greeneStreetRoadHeight = 6.255f;
constexpr auto greeneStreetEye =
    Maths::Vec3 {-0.15f, greeneStreetRoadHeight + eyeAboveFeet, -73.2f};

constexpr auto flyingPitchDegrees = -12.f;
} // namespace

bool Options::startsOnFoot() const
{
    auto opensWindow = snapshot.empty() && !measure;
    return onFoot || carView || (opensWindow && !x && !y && !z && !eyeHeight);
}

blendiny::View::FlyingCamera Options::camera() const
{
    auto camera = blendiny::View::FlyingCamera {};
    auto isOnFoot = startsOnFoot();
    auto start = isOnFoot ? greeneStreetEye : camera.getPosition();
    auto heightAboveGround = eyeHeight;

    if (isOnFoot && (x || z))
        heightAboveGround = eyeAboveFeet;

    start = {x.value_or(start.x), y.value_or(start.y), z.value_or(start.z)};

    if (heightAboveGround)
    {
        auto ground = blendiny::World::Terrain::embedded();
        start.y = ground.heightAt({start.x, start.z}) + *heightAboveGround;
    }

    auto pitch = pitchDegrees.value_or(isOnFoot ? 0.f : flyingPitchDegrees);
    camera.setPosition(start);
    camera.setDirection(Maths::radians(yawDegrees), Maths::radians(pitch));
    return camera;
}

std::optional<int> parseOptions(int argc, char* argv[], Options& options)
{
    auto cli = Args::Parser {"BlendiNY",
                             "An unofficial native port of Blendi's Manhattan."};

    cli.option("--snapshot",
               options.snapshot,
               "render one image to this PNG and exit, with no window");
    cli.flag("--measure",
             options.measure,
             "log frame times at the start view and at street level and exit, "
             "with no window");
    cli.option("--seconds", options.measuredSeconds, "time per measured view")
        .atLeast(0.1f);
    cli.flag("--no-shadows",
             options.noShadows,
             "leave the sun's shadows out of a snapshot or a measurement");
    cli.option("--credits",
               options.creditsScroll,
               "show the credits in a snapshot or a measurement, scrolled by this "
               "many points")
        .atLeast(0.f);
    cli.flag("--no-lens",
             options.noLens,
             "only tone map the picture, without the original's colour response");
    cli.flag("--no-traffic", options.noTraffic, "leave the streets without traffic");
    cli.flag("--no-people", options.noPeople, "leave the sidewalks without people");
    cli.option("--traffic-seconds",
               options.trafficSeconds,
               "let the traffic drive and the people walk for this long before a "
               "snapshot or a measured view")
        .atLeast(0.f);
    cli.option("--width", options.width, "image width in pixels").atLeast(1);
    cli.option("--height", options.height, "image height in pixels").atLeast(1);
    cli.flag("--on-foot",
             options.onFoot,
             "start on foot at the standing place nearest to --x and --z, in place "
             "of flying there; a window with no position starts on foot in SoHo");
    cli.option("--car-view",
               options.carView,
               "start in a car near there instead of on foot, seen by this camera");
    cli.option("--x", options.x, "start position in metres, + is crosstown");
    cli.option("--y", options.y, "start height above sea level in metres");
    cli.option("--z", options.z, "start position in metres, - is uptown");
    cli.option("--eye-height",
               options.eyeHeight,
               "start this many metres above the ground, in place of --y");
    cli.option("--yaw", options.yawDegrees, "degrees clockwise from uptown");
    cli.option("--pitch", options.pitchDegrees, "degrees above the horizon");
    cli.option("--walls",
               options.walls,
               "colour walls by building, or for debugging by type, frontage "
               "(party walls red, open sides blue, street fronts green), "
               "windows (from light to dark: wall, recess, frame, glass) or "
               "trim (from light to dark: trim, wall, metal, window)");

    return cli.exitCodeFor(cli.parse(argc, argv));
}
