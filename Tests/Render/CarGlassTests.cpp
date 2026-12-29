// The reference is ported from parts/cars.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
#include "FloatView.h"

#include <blendiny/Render/CarDetail.h>
#include <blendiny/Render/CarGlass.h>

#include <EACPModelsBlocks/Program/ComposedProgram.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>

using namespace nano;

namespace CarGlassTests
{
using namespace RenderTests;
using namespace blendiny::Render;
using blendiny::Traffic::numVehicleShells;
using blendiny::Traffic::VehicleShell;

namespace
{
constexpr auto cornersPerTriangle = std::size_t {3};

// One texel for each step up the middle of a pane.
struct OpacityShader final : EACPModels::Blocks::ComposedProgram
{
    OpacityShader() { compile(); }

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override
    {
        EACP_GPU_FIELDS(visitor, tint, across, glint, isSeenFromInside, steps)
    }

    void define() override
    {
        using namespace eacp::GPU;
        using EACPModels::Blocks::FullscreenCornerVertex;

        auto corner = vertexInput(&FullscreenCornerVertex::position);
        setPosition(float4(corner, 0.f, 1.f));

        auto up = fragmentCoordinate().x() / steps;
        auto glass = CarGlass {{.tint = tint,
                                .onPane = float2(across, up),
                                .glint = glint,
                                .isSeenFromInside = isSeenFromInside,
                                .edgeInPixel = constant(0.f)}};
        setFragment(float4(glass.mirroredShare, glass.opacity));
    }

    eacp::GPU::Uniform<eacp::GPU::Float> tint;
    eacp::GPU::Uniform<eacp::GPU::Float> across;
    eacp::GPU::Uniform<eacp::GPU::Float> glint;
    eacp::GPU::Uniform<eacp::GPU::Float> isSeenFromInside;
    eacp::GPU::Uniform<eacp::GPU::Float> steps;
};

struct GlassSample
{
    float tint = frontCarGlassTint;
    float across = 0.5f;
    float glint = 0.f;
    float isSeenFromInside = 0.f;
};

float smoothly(float from, float to, float value)
{
    const auto share = std::clamp((value - from) / (to - from), 0.f, 1.f);
    return share * share * (3.f - 2.f * share);
}

float expectedOpacity(const GlassSample& sample, float up)
{
    const auto privacy = smoothly(0.499f, 0.69f, sample.tint);
    const auto edge = std::min(
        {sample.across, 1.f - sample.across, 0.58f * up, 0.58f * (1.f - up)});
    const auto printed = 1.f - smoothly(0.01f, 0.022f, edge);
    const auto sunStrip = smoothly(0.748f, 0.976f, up);
    const auto foot = 1.f - smoothly(0.02f, 0.269f, up);

    auto opacity =
        std::lerp(sample.tint - 0.073f * (1.f - privacy) + 0.038f * privacy,
                  0.946f,
                  sample.glint);
    opacity = std::lerp(opacity, 0.936f, 0.76f * sunStrip + 0.271f * foot);
    opacity = std::lerp(opacity, 0.956f, printed);
    return opacity * (1.f - 0.32f * sample.isSeenFromInside);
}

struct OpacityView
{
    static constexpr auto numSteps = 64;
    static constexpr auto middle = numSteps / 2;

    eacp::Vector<FloatTexel> texelsOf(const GlassSample& sample)
    {
        view.shader.tint = sample.tint;
        view.shader.across = sample.across;
        view.shader.glint = sample.glint;
        view.shader.isSeenFromInside = sample.isSeenFromInside;
        view.shader.steps = (float) numSteps;
        return view.texels();
    }

    float middleOpacity(const GlassSample& sample)
    {
        return texelsOf(sample)[middle].alpha;
    }

    FloatView<OpacityShader> view {numSteps};
};

struct Ray
{
    Vec3 at(float distance) const { return start + direction * distance; }

    Vec3 start;
    Vec3 direction;
};

struct Hit
{
    float distance = 0.f;
    bool isFrontFace = false;
};

using Triangle = std::array<Vec3, 3>;

Vec3 middleOf(const Triangle& triangle)
{
    return (triangle[0] + triangle[1] + triangle[2]) * (1.f / 3.f);
}

Vec3 facingOf(const Triangle& triangle)
{
    return cross(triangle[1] - triangle[0], triangle[2] - triangle[0]);
}

std::optional<Hit> hitOn(const Triangle& triangle, const Ray& ray)
{
    const auto facing = facingOf(triangle);
    const auto towards = dot(facing, ray.direction);

    if (std::abs(towards) < 1e-9f)
        return std::nullopt;

    const auto distance = dot(facing, triangle[0] - ray.start) / towards;
    const auto place = ray.at(distance);

    for (auto corner = std::size_t {0}; corner < 3; ++corner)
    {
        const auto& from = triangle[corner];
        const auto& to = triangle[(corner + 1) % 3];

        if (dot(cross(to - from, place - from), facing) < 0.f)
            return std::nullopt;
    }

    return Hit {.distance = distance, .isFrontFace = towards < 0.f};
}

enum class Side
{
    Front,
    Back
};

// The distance of the first hit from that side behind `nearest`.
float nextHit(const eacp::Vector<Triangle>& triangles,
              const Ray& ray,
              Side side,
              float nearest = 0.f)
{
    auto first = std::numeric_limits<float>::infinity();

    for (const auto& triangle: triangles)
        if (const auto hit = hitOn(triangle, ray);
            hit && hit->isFrontFace == (side == Side::Front)
            && hit->distance > nearest)
            first = std::min(first, hit->distance);

    return first;
}

// The lining, and the black parts that windows look out on or have behind them.
bool isDarkTrim(const CarVertex& vertex)
{
    constexpr auto brightest = 0x3a;
    const auto& colour = vertex.colour.values;
    return vertex.part == CarPart::Trim
           && std::max({colour[0], colour[1], colour[2]}) <= brightest;
}

struct Body
{
    Body(const CarDetailShapes& shapes, VehicleShell shell)
    {
        const auto vertices = shapes.verticesOf(shell);
        const auto indices = shapes.indicesOf(formOf(shell));

        for (auto first = std::size_t {0}; first < indices.size();
             first += cornersPerTriangle)
        {
            const auto& corner = vertices[indices[first]];
            const auto triangle = Triangle {corner.position,
                                            vertices[indices[first + 1]].position,
                                            vertices[indices[first + 2]].position};

            if (corner.part == CarPart::Glass)
                glass.add(triangle);
            else if (isDarkTrim(corner))
                dark.add(triangle);
            else
                bright.add(triangle);
        }
    }

    eacp::Vector<Triangle> dark;
    eacp::Vector<Triangle> bright;
    eacp::Vector<Triangle> glass;
};

struct Leaks
{
    int rays = 0;
    int leaking = 0;
};

// Rays through the near windows have to end on something dark that is drawn, or leave
// through another window. Back faces are not drawn.
Leaks leaksOf(const Body& body, const Vec3& eye)
{
    auto leaks = Leaks {};

    for (const auto& pane: body.glass)
    {
        const auto ray = Ray {eye, normalize(middleOf(pane) - eye)};
        const auto entry = hitOn(pane, ray);

        if (!entry || !entry->isFrontFace)
            continue;

        const auto isHidden = std::min(nextHit(body.dark, ray, Side::Front),
                                       nextHit(body.bright, ray, Side::Front))
                              < entry->distance;

        if (isHidden)
            continue;

        constexpr auto thickness = 1e-3f;
        const auto inside = entry->distance + thickness;
        const auto lining = nextHit(body.dark, ray, Side::Front, inside);
        const auto paint = nextHit(body.bright, ray, Side::Front, inside);
        const auto exit = nextHit(body.glass, ray, Side::Back, inside);
        const auto closed = std::min(lining, exit);

        ++leaks.rays;

        if (!std::isfinite(closed) || paint < closed)
            ++leaks.leaking;
    }

    return leaks;
}
} // namespace

auto tCarGlassOpacity = test("CarGlass/shaderMatchesTheReference") =
    whereThereIsAGpu(
        []
        {
            auto view = OpacityView {};

            for (auto tint: {frontCarGlassTint, 0.674f, 0.72f, 0.792f})
                for (auto across: {0.5f, 0.017f, 0.004f})
                    for (auto glint: {0.f, 0.4f, 1.f})
                        for (auto inside: {0.f, 1.f})
                        {
                            const auto sample =
                                GlassSample {tint, across, glint, inside};
                            const auto texels = view.texelsOf(sample);

                            for (auto step = 0; step < OpacityView::numSteps; ++step)
                            {
                                const auto up =
                                    ((float) step + 0.5f) / OpacityView::numSteps;
                                check(std::abs(texels[step].alpha
                                               - expectedOpacity(sample, up))
                                      < 1e-3f);
                            }
                        }
        });

auto tCarGlassRule = test(
    "CarGlass/rearWindowsAndGrazingViewsHideMoreAndTheInsideLess") =
    whereThereIsAGpu(
        []
        {
            auto view = OpacityView {};
            const auto front = view.middleOpacity({});
            const auto rear = view.middleOpacity(
                {.tint = rearCarGlassTintOf(VehicleShell::Saloon)});

            check(std::abs(front - 0.312f) < 0.002f);
            check(rear > 0.7f && rear < 0.72f);
            check(std::abs(view.middleOpacity({.glint = 1.f}) - 0.946f) < 0.002f);
            check(std::abs(view.middleOpacity({.isSeenFromInside = 1.f})
                           - 0.68f * front)
                  < 0.002f);
            check(std::abs(view.middleOpacity({.across = 0.002f}) - 0.956f)
                  < 0.002f);

            const auto fromInside =
                view.texelsOf({.isSeenFromInside = 1.f})[OpacityView::middle];
            check(length(fromInside.colour) == 0.f);
        });

auto tCarGlassTints = test("CarGlass/onlyPanesBehindTheDriverHaveTheRearTint") = []
{
    const auto shapes = makeCarDetailShapes();

    for (auto shell = 0; shell < numVehicleShells; ++shell)
    {
        const auto rearTint = rearCarGlassTintOf((VehicleShell) shell);
        auto numFront = 0;

        for (const auto& vertex: shapes.glassVerticesOf((VehicleShell) shell))
        {
            if (vertex.part == CarPart::Trim)
                continue;

            const auto tint = (float) vertex.colour.values[3] / 255.f;
            const auto isFront = std::abs(tint - frontCarGlassTint) < 0.003f;
            check(isFront || std::abs(tint - rearTint) < 0.003f);
            numFront += isFront ? 1 : 0;

            if (vertex.position.z < -0.4f)
                check(isFront);
        }

        check(numFront > 0);
    }
};

auto tCarGlassRuns = test("CarGlass/windowsAreKeptOutOfTheOpaqueRun") = []
{
    const auto shapes = makeCarDetailShapes();

    for (auto shell = 0; shell < numVehicleShells; ++shell)
    {
        const auto vertices = shapes.verticesOf((VehicleShell) shell);
        const auto form = formOf((VehicleShell) shell);
        const auto all = shapes.indicesOf(form);
        const auto opaque = shapes.opaqueIndicesOf(form);
        const auto windows = all.subspan(opaque.size());

        check(opaque.size() % cornersPerTriangle == 0);
        check(!windows.empty());

        for (auto index: opaque)
            check(vertices[index].part != CarPart::Glass);

        for (auto index: windows)
            check(vertices[index].part == CarPart::Glass);

        // From inside first, then from outside.
        const auto glass = shapes.glassVerticesOf((VehicleShell) shell);
        check(glass.size() >= 2 * windows.size());

        for (auto corner = std::size_t {0}; corner < windows.size(); ++corner)
        {
            check(glass[corner].part == CarPart::GlassFromInside);
            check(glass[windows.size() + corner].part == CarPart::Glass);
        }

        for (auto first = std::size_t {0}; first < windows.size();
             first += cornersPerTriangle)
        {
            const auto facingAt = [&](std::size_t place)
            {
                return facingOf({glass[place].position,
                                 glass[place + 1].position,
                                 glass[place + 2].position});
            };

            const auto inwards = facingAt(first);
            const auto outwards = facingAt(windows.size() + first);
            check(length(inwards + outwards) < 1e-5f);
        }

        for (auto corner = 2 * windows.size(); corner < glass.size(); ++corner)
            check(length(glass[corner].position) == 0.f);
    }
};

auto tCarGlassLining = test("CarGlass/noWindowShowsTheBackOfABody") = []
{
    const auto shapes = makeCarDetailShapes();
    constexpr auto eyes = std::array {Vec3 {4.f, 1.6f, 0.5f},
                                      Vec3 {-4.f, 1.f, -2.f},
                                      Vec3 {2.5f, 2.6f, 4.f},
                                      Vec3 {-3.f, 1.7f, 6.f},
                                      Vec3 {0.7f, 1.7f, -7.f},
                                      Vec3 {-3.f, 4.5f, -5.f},
                                      Vec3 {0.4f, 2.4f, 8.f},
                                      Vec3 {3.f, 9.f, -1.f}};

    for (auto shell = 0; shell < numVehicleShells; ++shell)
    {
        const auto body = Body {shapes, (VehicleShell) shell};
        auto total = Leaks {};

        for (const auto& eye: eyes)
        {
            const auto leaks = leaksOf(body, eye);
            total.rays += leaks.rays;
            total.leaking += leaks.leaking;
        }

        constexpr auto shareAtSeams = 0.01f;
        check(total.rays > 50);
        check((float) total.leaking <= shareAtSeams * (float) total.rays);

        if ((float) total.leaking > shareAtSeams * (float) total.rays)
            std::printf(
                "Shell %d: %d of %d rays leak\n", shell, total.leaking, total.rays);
    }
};
} // namespace CarGlassTests
