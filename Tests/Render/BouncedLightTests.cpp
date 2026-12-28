#include "ColourResponseReference.h"
#include "FloatView.h"
#include "Offscreen.h"
#include "SkyExposureReference.h"

#include <blendiny/Render/BouncedLight.h>
#include <blendiny/World/Terrain.h>

#include <array>
#include <cmath>

using namespace nano;

namespace BouncedLightTests
{
using namespace RenderTests;

using blendiny::Render::BakedMapLevels;
using blendiny::Render::BakedMapTexture;
using blendiny::Render::BouncedLight;
using blendiny::World::BakedMap;
using blendiny::World::BakedMapKind;
using blendiny::World::Terrain;

constexpr auto nearLight = 0.0005f;
constexpr auto greeneStreet = Vec3 {-0.15f, 6.255f, -73.2f};

struct LitPlace
{
    Vec3 position;
    Vec3 arriving;
};

// Lens.md, section 7, "Baked files".
constexpr LitPlace litPlaces[] = {
    {{0.f, 1.5f, 0.f}, {}},
    {{0.f, 1.5f, -60.f}, {}},
    {{114.219f, 20.32f, -6311.719f}, {0.0493f, 0.0311f, 0.0213f}},
    {{-172.656f, 19.54f, -6337.031f}, {0.0765f, 0.0556f, 0.0426f}},
    {{-1034.f, 30.f, -7208.f}, {}},
};

const BakedMapLevels& embeddedMap()
{
    static const auto levels = BakedMapLevels {BakedMap::embeddedBouncedLight()};
    return levels;
}

using Slices = std::array<std::uint8_t, 3>;

// Light from all around that is the same everywhere in a slice, over streets at sea
// level.
BakedMapLevels uniformSlices(const Slices& brightness)
{
    auto map = BakedMap {.grid = {.kind = BakedMapKind::BouncedLight,
                                  .columns = 2817,
                                  .rows = 4,
                                  .origin = {-100.f, -10.f},
                                  .cellSize = 8.4375f}};
    const auto columnsPerSlice = map.grid.columns / map.grid.numSlices();

    for (auto row = 0; row < map.grid.rows; ++row)
        for (auto column = 0; column < map.grid.columns; ++column)
        {
            const auto light = brightness[column / columnsPerSlice];
            const auto half = (std::uint8_t) (light / 2);
            map.texels.add(light);
            map.texels.add(half);
            map.texels.add(half);
            map.texels.add(std::uint8_t {0});
        }

    return BakedMapLevels {std::move(map)};
}

struct ArrivingShader final : EACPModels::Blocks::ComposedProgram
{
    ArrivingShader() { compile(); }

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override
    {
        EACP_GPU_FIELDS(visitor, start, step, normal)
        light.visit(visitor);
    }

    void define() override
    {
        using namespace eacp::GPU;
        using EACPModels::Blocks::FullscreenCornerVertex;

        auto corner = vertexInput(&FullscreenCornerVertex::position);
        setPosition(float4(corner, 0.f, 1.f));

        auto index = fragmentCoordinate().x() - 0.5f;
        setFragment(float4(light.arrivingAt(start + step * index, normal), 1.f));
    }

    // Each texel looks one step further.
    eacp::GPU::Uniform<eacp::GPU::Float3> start;
    eacp::GPU::Uniform<eacp::GPU::Float3> step;
    eacp::GPU::Uniform<eacp::GPU::Float3> normal;

    BouncedLight light;
};

struct ArrivingView
{
    ArrivingView(const BakedMapLevels& levels, int numSteps)
        : map(levels)
        , view(numSteps)
    {
        view.shader.light.set(map);
    }

    eacp::Vector<FloatTexel>
        along(const Vec3& start, const Vec3& step, const Vec3& normal)
    {
        view.shader.start = start;
        view.shader.step = step;
        view.shader.normal = normal;
        return view.texels();
    }

    BakedMapTexture map;
    FloatView<ArrivingShader> view;
};

auto tTable = test("BouncedLight/referenceMatchesTheTableOfPlaces") = []
{
    for (const auto& place: litPlaces)
        check(
            nearlyEqual(expectedBouncedLight(embeddedMap(), place.position, upwards),
                        place.arriving,
                        nearLight));
};

auto tShaderTable = test("BouncedLight/shaderMatchesTheTableAndTheReference") =
    whereThereIsAGpu(
        []
        {
            constexpr auto numHeights = 64;
            auto view = ArrivingView {embeddedMap(), numHeights};

            for (const auto& place: litPlaces)
                check(nearlyEqual(view.along(place.position, {}, upwards)[0].colour,
                                  place.arriving,
                                  nearLight));

            constexpr auto step = Vec3 {0.7f, 2.1f, -1.3f};
            constexpr auto outsideTheMap = Vec3 {-4600.f, 0.f, 0.f};

            for (const auto& start: {litPlaces[2].position,
                                     litPlaces[3].position,
                                     greeneStreet,
                                     outsideTheMap})
                for (const auto& normal:
                     {upwards, north, west, normalize(Vec3 {0.4f, -0.6f, 0.5f})})
                {
                    const auto found = view.along(start, step, normal);

                    for (auto index = 0; index < numHeights; ++index)
                        check(nearlyEqual(
                            found[index].colour,
                            expectedBouncedLight(
                                embeddedMap(), start + step * (float) index, normal),
                            nearLight));
                }
        });

auto tSlicesApart = test("BouncedLight/slicesDoNotMixAtTheirEdges") =
    whereThereIsAGpu(
        []
        {
            constexpr auto numSteps = 4096;
            constexpr auto start = Vec3 {-200.f, 2.f, 5.f};
            constexpr auto step = Vec3 {2.f, 0.f, 0.f};

            auto dark = ArrivingView {uniformSlices({0, 255, 255}), numSteps};
            for (const auto& texel: dark.along(start, step, upwards))
                check(luminanceOf(texel.colour) == 0.f);

            auto lit = ArrivingView {uniformSlices({200, 0, 0}), numSteps};
            auto numLit = 0;
            auto brightest = 0.f;
            auto dimmest = 1.f;

            for (const auto& texel: lit.along(start, step, upwards))
                if (const auto light = luminanceOf(texel.colour); light > 0.f)
                {
                    ++numLit;
                    brightest = std::max(brightest, light);
                    dimmest = std::min(dimmest, light);
                }

            check(numLit > 3900);
            check(brightest - dimmest < 0.002f * brightest);
        });

auto tHeights = test("BouncedLight/changesSmoothlyWithHeight") = whereThereIsAGpu(
    []
    {
        constexpr auto numSteps = 1300;
        constexpr auto start = Vec3 {3000.f, 0.2f, 5.f};
        constexpr auto step = Vec3 {0.f, 0.1f, 0.f};

        auto view = ArrivingView {uniformSlices({250, 120, 30}), numSteps};
        const auto lights = view.along(start, step, upwards);

        for (auto index = 1; index < numSteps; ++index)
        {
            const auto change = luminanceOf(lights[index].colour)
                                - luminanceOf(lights[index - 1].colour);
            check(change <= 1e-5f);
            check(change > -0.01f * luminanceOf(lights[0].colour));
        }

        check(luminanceOf(lights[numSteps - 1].colour) == 0.f);
    });

auto tSoho = test("BouncedLight/reachesTheStreetsOfSoho") = []
{
    const auto terrain = Terrain::embedded();
    constexpr auto halfSize = 160;
    constexpr auto spacing = 8;
    auto numPlaces = 0;
    auto numLit = 0;

    for (auto x = -halfSize; x <= halfSize; x += spacing)
        for (auto z = -halfSize; z <= halfSize; z += spacing)
        {
            const auto ground = terrain.heightAt({(float) x, (float) z});
            const auto light = luminanceOf(expectedBouncedLight(
                embeddedMap(), {(float) x, ground, (float) z}, upwards));

            check(light < 0.15f);
            ++numPlaces;
            numLit += light > 0.001f ? 1 : 0;
        }

    check(numLit > 0.9f * (float) numPlaces);
    check(luminanceOf(expectedBouncedLight(embeddedMap(), greeneStreet, upwards))
          > 0.01f);
};
} // namespace BouncedLightTests
