#include "Offscreen.h"

#include <blendiny/Render/WallRenderer.h>

#include <eacp/Core/Maths/Constants.h>

#include <cmath>

using namespace nano;

namespace GlassTests
{
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
constexpr auto east = Vec3 {1.f, 0.f, 0.f};

constexpr auto tealGlass = 0;
constexpr auto oneWorldTradeGlass = 8;

constexpr auto betweenTheHouses = 10.f;
constexpr auto aboveTheSkyline = 400.f;

constexpr auto clearlyDifferent = 0.03f;

// A pane straight ahead of the eye and as high as it.
struct Pane
{
    // Where it faces without its lean.
    Vec3 facing = south;

    // Positive leans back, towards the sky.
    float leanDegrees = 0.f;

    float height = aboveTheSkyline;
    int finish = tealGlass;
};

Vec3 normalOf(const Pane& pane)
{
    const auto lean = eacp::Maths::radians(pane.leanDegrees);
    return pane.facing * std::cos(lean) + upwards * std::sin(lean);
}

// A wall whose quad only shows the middle of one window.
WallMesh wallAround(const Pane& pane)
{
    constexpr auto halfSize = 0.3f;
    constexpr auto metresAway = 4.f;
    constexpr auto bays = 10;
    constexpr auto bayWidth = 1.55f * 0.934f;
    constexpr auto storeyHeight = 4.f;
    constexpr auto storeys = 10;
    constexpr auto middleOfBay = 5.5f * bayWidth;
    constexpr auto middleOfWindow = 5.6f * storeyHeight;

    const auto normal = normalOf(pane);
    const auto along = cross(upwards, pane.facing);
    const auto up = cross(normal, along);
    const auto centre = upwards * pane.height - pane.facing * metresAway;

    auto mesh = WallMesh {};
    auto building = BuildingRecord {};
    building.type = 7;
    building.finish = (std::uint8_t) pane.finish;
    mesh.buildings.add(building);

    auto wall = WallRecord {};
    wall.width = bayWidth * (float) bays;
    wall.rise = storeyHeight * (float) storeys;
    wall.floors = storeys + 1;
    wall.frontage = 2;
    wall.floorY = pane.height - middleOfWindow;
    mesh.walls.add(wall);

    for (auto [x, y]: {std::pair {-1.f, -1.f}, {1.f, -1.f}, {1.f, 1.f}, {-1.f, 1.f}})
    {
        const auto position = centre + along * (x * halfSize) + up * (y * halfSize);
        mesh.vertices.add(
            {position, middleOfBay + x * halfSize, packedNormal(normal), {0}});
        mesh.bounds.include(position);
    }

    for (auto index: {0, 1, 2, 0, 2, 3})
        mesh.indices.add((std::uint32_t) index);

    return mesh;
}

struct PaneView final : eacp::GPU::GPUView
{
    PaneView(int samples, const Pane& paneToShow)
        : pane(paneToShow)
        , walls(samples, WallColours::plain)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});
        walls.setLight(withoutAir(mattDaylight()));
        walls.add(wallAround(pane));
    }

    void render(eacp::GPU::Frame& frame) override
    {
        constexpr auto fieldOfView = std::numbers::pi_v<float> / 3.f;
        const auto eye = upwards * pane.height;

        {
            auto pass = scene.beginPass(frame, {});
            walls.draw(pass,
                       Mat4::perspectiveReversedZ(1.f, fieldOfView, 0.09f)
                           * Mat4::lookAt(eye, eye - pane.facing, upwards));
        }

        scene.present(frame);
    }

    Pane pane;
    WallRenderer walls;
    SceneTarget scene;
};

Color colourOf(OffscreenView& view, const Pane& pane)
{
    auto paneView = PaneView {view.scene.sampleCount(), pane};
    const auto image = paneView.renderToImage(1.f);
    check(image.isValid());

    const auto colour = image.at(middle, middle);
    check(!isUntouched(colour));
    return colour;
}

float brightnessOf(const Color& colour)
{
    return (colour.r + colour.g + colour.b) / 3.f;
}

bool isBrighter(const Color& a, const Color& b)
{
    return brightnessOf(a) > brightnessOf(b) + clearlyDifferent;
}

bool isBluer(const Color& a, const Color& b)
{
    return a.b - a.r > b.b - b.r + clearlyDifferent;
}

bool isAlike(const Color& a, const Color& b)
{
    constexpr auto twoSteps = 2.01f / 255.f;
    return eacp::Testing::isNearColor(a, b, twoSteps);
}
} // namespace

auto tNeighbours = test("Glass/windowsThatFaceEastMirrorBrighterHouses") = onGpu(
    [](OffscreenView& view)
    {
        const auto towards = [&](const Vec3& facing)
        { return colourOf(view, {.facing = facing, .height = betweenTheHouses}); };

        check(isBrighter(towards(east), towards(south)));
        check(isBrighter(towards(south), towards(west)));
        check(isAlike(towards(south), towards(north)));
    });

auto tSun = test("Glass/onlyWindowsThatFaceTheSunMirrorIt") = onGpu(
    [](OffscreenView& view)
    {
        // Leans half as far as the sun is high, so that it mirrors the sun.
        constexpr auto leanDegrees = 25.9f;
        const auto sun = mattDaylight().towardsSun;
        const auto belowTheSun = normalize(Vec3 {sun.x, 0.f, sun.z});

        const auto lit =
            colourOf(view, {.facing = belowTheSun, .leanDegrees = leanDegrees});
        const auto unlit = colourOf(
            view, {.facing = belowTheSun * -1.f, .leanDegrees = leanDegrees});

        check(isBrighter(lit, unlit));
    });

auto tSky = test("Glass/windowsThatLeanBackMirrorHigherSky") = onGpu(
    [](OffscreenView& view)
    {
        for (auto finish: {tealGlass, oneWorldTradeGlass})
        {
            const auto leaning = [&](float degrees)
            {
                return colourOf(
                    view,
                    {.facing = north, .leanDegrees = degrees, .finish = finish});
            };

            check(isBluer(leaning(20.f), leaning(0.f)));
            check(!isBluer(leaning(-20.f), leaning(0.f)));
        }
    });

auto tGround = test("Glass/oneWorldTradeMirrorsTheGroundWhereItLeansOut") = onGpu(
    [](OffscreenView& view)
    {
        const auto leaning = [&](float degrees)
        {
            return colourOf(view,
                            {.leanDegrees = degrees, .finish = oneWorldTradeGlass});
        };

        check(isBrighter(leaning(0.f), leaning(-20.f)));
    });

auto tTower = test("Glass/oneWorldTradesFacesDifferByDirectionAndLean") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto leanOfTheInvertedTriangles = 3.34f;

        const auto face = [&](const Vec3& facing, float degrees)
        {
            return colourOf(view,
                            {.facing = facing,
                             .leanDegrees = degrees,
                             .finish = oneWorldTradeGlass});
        };

        check(isBrighter(face(west, 0.f), face(east, 0.f)));
        check(isBrighter(face(south, 0.f), face(south, leanOfTheInvertedTriangles)));
    });
} // namespace GlassTests
