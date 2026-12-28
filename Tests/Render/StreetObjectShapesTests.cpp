#include <blendiny/Render/StreetObjectShapes.h>

#include <NanoTest/NanoTest.h>

#include <cmath>
#include <initializer_list>

using namespace nano;

namespace StreetObjectShapesTests
{
using namespace blendiny::Render;
using enum StreetObjectShape;

namespace
{
struct ExpectedSize
{
    StreetObjectShape shape;
    float width;
    float height;
};

bool isNearSize(float actual, float expected)
{
    return std::abs(actual - expected) < 0.03f;
}
} // namespace

auto tObjectSizes = test("StreetObjectShapes/haveTheOriginalsSizes") = []
{
    const auto shapes = makeStreetObjectShapes();

    for (auto [shape, width, height]:
         {ExpectedSize {Hydrant, 0.366f, 0.86f},
          ExpectedSize {RingRack, 0.758f, 0.804f},
          ExpectedSize {HoopRack, 0.919f, 0.869f},
          ExpectedSize {WireBin, 0.646f, 0.89f},
          ExpectedSize {LinedBin, 0.66f, 0.945f},
          ExpectedSize {BlueRecyclingBin, 0.66f, 0.991f},
          ExpectedSize {CompactorBin, 0.644f, 1.313f},
          ExpectedSize {BacklessBench, 2.286f, 0.592f},
          ExpectedSize {BenchWithBack, 2.286f, 0.866f},
          ExpectedSize {ParkBench, 1.98f, 0.866f},
          ExpectedSize {Swings, 2.898f, 2.42f},
          ExpectedSize {PlayFrame, 2.024f, 2.764f},
          ExpectedSize {RoofedPlayFrame, 2.024f, 3.48f},
          ExpectedSize {LowPlayFrame, 2.024f, 3.48f},
          ExpectedSize {PlayDeck, 1.508f, 2.445f},
          ExpectedSize {LowPlayDeck, 1.508f, 2.155f},
          ExpectedSize {SecondPlayDeck, 2.024f, 3.48f},
          ExpectedSize {PlayBridge, 2.417f, 2.281f},
          ExpectedSize {ClimbingWall, 2.51f, 2.61f},
          ExpectedSize {BackClimbingWall, 2.51f, 2.61f},
          ExpectedSize {MonkeyBars, 1.648f, 2.42f},
          ExpectedSize {PhoneKiosk, 0.358f, 3.091f},
          ExpectedSize {BusShelter, 4.12f, 2.569f},
          ExpectedSize {SubwayStairs, 4.24f, 2.086f},
          ExpectedSize {Newsstand, 3.371f, 2.738f},
          ExpectedSize {SubwayElevator, 2.234f, 3.054f}})
    {
        const auto& bounds = shapes[shape].bounds;
        check(isNearSize(bounds.maximum.x - bounds.minimum.x, width));
        check(isNearSize(bounds.maximum.y, height));
    }
};

auto tObjectFeet = test("StreetObjectShapes/reachJustBelowTheGround") = []
{
    const auto shapes = makeStreetObjectShapes();

    for (auto index = 0; index < numStreetObjectShapes; ++index)
    {
        const auto shape = (StreetObjectShape) index;

        if (shape == PlayBridge)
            continue;

        const auto staysLevel = shape == PhoneKiosk || shape == Newsstand
                                || shape == SubwayElevator || shape == PlayFrame
                                || shape == RoofedPlayFrame || shape == LowPlayFrame
                                || shape == ClimbingWall || shape == BackClimbingWall
                                || shape == MonkeyBars;
        const auto lowest = staysLevel ? -0.34f : shape == Swings ? -0.1f : -0.06f;
        const auto foot = shapes[shape].bounds.minimum.y;

        check(foot < 0.f && foot > lowest);
    }
};

auto tObjectShelterFront = test("StreetObjectShapes/shelterIsOpenTowardsPlusZ") = []
{
    const auto shapes = makeStreetObjectShapes();
    const auto& shelter = shapes[BusShelter];

    auto numAtBack = 0;
    auto numAtFront = 0;

    for (auto index = 0; index < shelter.indexCount; ++index)
    {
        const auto vertex = (int) shapes.indices[shelter.firstIndex + index];
        const auto& [x, y, z] = shapes.vertices[vertex].position;
        const auto isInTheWay = y < 1.9f && x < 1.6f;

        numAtBack += isInTheWay && z < -0.45f;
        numAtFront += isInTheWay && z > 0.1f;
    }

    check(numAtBack > 0);
    check(numAtFront == 0);
};

auto tObjectArms = test("StreetObjectShapes/lampArmsReachTowardsPlusZ") = []
{
    const auto shapes = makeStreetObjectShapes();

    for (auto shape: {Lamp, TallLamp, CurvedLamp})
    {
        const auto& bounds = shapes[shape].bounds;
        check(isNearSize(bounds.maximum.z, lampArmReach + 0.378f));
        check(bounds.minimum.z > -0.2f);
        check(bounds.maximum.x < 0.21f);
        check(bounds.maximum.y > 8.f && bounds.maximum.y < 9.4f);
    }
};

auto tObjectFades = test("StreetObjectShapes/largerOnesAreSeenFromFurtherAway") = []
{
    const auto shapes = makeStreetObjectShapes();

    check(shapes[Hydrant].fadeEnd() > 70.f);
    check(shapes[Hydrant].fadeEnd() < shapes[LinedBin].fadeEnd());
    check(shapes[LinedBin].fadeEnd() < shapes[BenchWithBack].fadeEnd());
    check(shapes[BenchWithBack].fadeEnd() < shapes[Lamp].fadeEnd());
    check(shapes[Lamp].fadeEnd() <= 400.f);
    check(shapes[Hydrant].largestShadowTexel() < shapes[Lamp].largestShadowTexel());
};

auto tObjectWinding = test("StreetObjectShapes/trianglesFaceTheirNormals") = []
{
    const auto shapes = makeStreetObjectShapes();
    check(shapes.indices.size() % 3 == 0);

    for (auto first = 0; first < shapes.indices.size(); first += 3)
    {
        const auto corner = [&](int index) -> const StreetObjectVertex&
        { return shapes.vertices[(int) shapes.indices[first + index]]; };

        const auto& a = corner(0);
        const auto facing =
            cross(corner(1).position - a.position, corner(2).position - a.position);

        // Triangles at the middle of a closed end have no area.
        if (length(facing) < 1.0e-7f)
            continue;

        check(dot(facing, unpackedNormal(a.normal)) > 0.f);
    }
};

auto tObjectCosts = test("StreetObjectShapes/stayCheap") = []
{
    const auto shapes = makeStreetObjectShapes();

    for (const auto& part: shapes.parts)
    {
        check(part.indexCount > 0);
        check(part.indexCount / 3 < 1100);
    }

    check(shapes.vertices.size() < 14000);
};
} // namespace StreetObjectShapesTests
