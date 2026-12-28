#include "Offscreen.h"

#include <blendiny/Render/ContactPass.h>
#include <blendiny/Render/ContactShade.h>

#include <EACPModelsBlocks/Program/FullscreenTriangle.h>

#include <cmath>

using namespace nano;

namespace ContactShadeTests
{
using namespace RenderTests;

using blendiny::Render::ContactPass;
using blendiny::Render::ContactShade;
using blendiny::Render::Lens;
using blendiny::Render::SceneSurface;
using eacp::GPU::TextureFormat;
using EACPModels::SceneCamera;

constexpr auto probeFormat = TextureFormat::RGBA32Float;
constexpr auto eyeHeight = 1.65f;
constexpr auto fieldOfView = 65.f * std::numbers::pi_v<float> / 180.f;

// Shows the contact shading of a scene at every pixel.
struct ProbeShader final : EACPModels::Blocks::ComposedProgram
{
    ProbeShader() { compile(); }

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override
    {
        EACP_GPU_FIELDS(visitor, scene)
        surface.visit(visitor);
        contact.visit(visitor);
    }

    void define() override
    {
        using namespace eacp::GPU;
        using EACPModels::Blocks::FullscreenCornerVertex;

        auto corner = vertexInput(&FullscreenCornerVertex::position);
        setPosition(float4(corner, 0.f, 1.f));

        auto pixel = fragmentCoordinate().xy();
        auto position = surface.positionAt(pixel);
        auto facing = surface.facingAt(pixel, position);
        auto nearby =
            blendiny::Render::surfacesNear(scene, surface, pixel, position);
        auto white = float3(constant(1.f), 1.f, 1.f);
        auto shaded = contact.fallOn(*this, white, surface, pixel, position, facing);
        auto lost = load(contact.contacts, toInt(pixel), 0).w();

        setFragment(float4(shaded.y(), nearby.occlusion, exp(-lost), 1.f));
    }

    eacp::GPU::Uniform<eacp::GPU::Texture2D> scene;
    SceneSurface surface;
    ContactShade contact;
};

struct Probe
{
    // Of white, after the blur.
    float shaded = 0.f;

    // Of this pixel alone.
    float occlusion = 0.f;
    float keptLight = 0.f;

    float unused = 0.f;
};

struct ProbeView final : eacp::GPU::GPUView
{
    ProbeView(int samples, int widthToUse, int heightToUse)
        : width(widthToUse)
        , height(heightToUse)
        , renderer(samples)
        , scene(samples, Lens::on)
        , written(eacp::GPU::Device::shared().makeTexture({.width = widthToUse,
                                                           .height = heightToUse,
                                                           .format = probeFormat,
                                                           .renderTarget = true},
                                                          nullptr))
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) width, (float) height});
        renderer.setLight(withoutAir(mattDaylight()));

        auto pipeline = eacp::GPU::RenderPipelineDescriptor {};
        pipeline.colorFormat = eacp::GPU::pixelFormatFor(probeFormat);
        shader.setVertices(EACPModels::Blocks::fullscreenCorners);
        shader.prepare(pipeline);

        camera.nearPlane = 0.09f;
        camera.verticalFov = fieldOfView;
        lookTowards(north);
    }

    void lookTowards(const Vec3& direction)
    {
        camera.eye = {0.f, eyeHeight, 0.f};
        camera.view = Mat4::lookAt(camera.eye, camera.eye + direction, upwards);
    }

    void addPlane(const Vec3& place, const Vec3& normal)
    {
        constexpr auto halfSize = 3000.f;
        const auto aside =
            std::abs(normal.x) < 0.9f ? Vec3 {1.f, 0.f, 0.f} : Vec3 {0.f, 1.f, 0.f};
        auto mesh = Mesh {};
        addBoxFace(mesh,
                   place - normal * halfSize,
                   halfSize,
                   normal,
                   normalize(cross(normal, aside)),
                   Color::white());
        renderer.add(mesh);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        const auto projection = Mat4::perspectiveReversedZ(
            (float) width / (float) height, camera.verticalFov, camera.nearPlane);

        {
            auto pass = scene.beginPass(frame, {});
            renderer.draw(pass, projection * camera.view);
        }

        const auto* drawn = scene.sceneWithDepth();
        const auto* contacts =
            drawn != nullptr ? contactPass.draw(frame, *drawn, camera) : nullptr;
        check(contacts != nullptr);

        if (contacts != nullptr)
        {
            auto pass = frame.beginPass(written);
            shader.scene = *drawn;
            shader.surface.set(*drawn, camera);
            shader.contact.set(*contacts);
            pass.draw(shader);
        }

        auto pass = frame.beginPass();
    }

    eacp::Vector<Probe> probes()
    {
        check(renderToImage(1.f).isValid());

        auto read = eacp::Vector<Probe> {};
        read.resize(width * height);
        written.read(read.data());
        return read;
    }

    int width;
    int height;
    MeshRenderer renderer;
    SceneTarget scene;
    ContactPass contactPass;
    SceneCamera camera;
    ProbeShader shader;
    eacp::GPU::Texture written;
};

std::function<void()> withContacts(void (*body)(int samples))
{
    return [body]
    {
        if (!eacp::GPU::Device::shared().isValid())
        {
            std::puts("SKIPPED: no GPU");
            return;
        }

        for (auto samples: {1, 4})
            body(samples);
    };
}

struct Place
{
    float fromWall;
    float occlusion;
    float keptLight;
};

// Lens.md, section 7.
constexpr Place places[] = {{0.05f, 4.43f, 0.45f},
                            {0.1f, 3.12f, 0.63f},
                            {0.2f, 2.30f, 0.72f},
                            {0.4f, 0.92f, 0.88f},
                            {0.8f, 0.03f, 1.f},
                            {2.f, 0.f, 1.f}};

constexpr auto tableWidth = 1920;
constexpr auto tableHeight = 1080;

float downAtOneMetre(int row)
{
    const auto down = ((float) row + 0.5f) / (float) tableHeight * 2.f - 1.f;
    return down * std::tan(fieldOfView / 2.f);
}

int rowOfFloor(float distance)
{
    const auto down = eyeHeight / distance / std::tan(fieldOfView / 2.f);
    return (int) ((down + 1.f) / 2.f * (float) tableHeight);
}

struct RowMean
{
    float occlusion = 0.f;
    float keptLight = 0.f;
};

// The wall is moved by less than a pixel, so that the middle of the row's pixels
// is exactly this far from it.
RowMean meanOfRow(int row, float fromWall)
{
    constexpr auto numColumns = 64;
    constexpr auto oneSample = 1;

    auto view = ProbeView {oneSample, tableWidth, tableHeight};
    view.addPlane({}, upwards);
    view.addPlane({0.f, 0.f, -eyeHeight / downAtOneMetre(row) - fromWall}, south);

    const auto probes = view.probes();
    auto mean = RowMean {};

    for (auto column = 0; column < numColumns; ++column)
    {
        const auto x = (tableWidth - numColumns) / 2 + column;
        const auto& probe = probes[row * tableWidth + x];
        mean.occlusion += probe.occlusion / (float) numColumns;
        mean.keptLight += probe.keptLight / (float) numColumns;
    }

    return mean;
}

auto tTable = test("ContactShade/matchesTheTableBesideAWall") = []
{
    if (!eacp::GPU::Device::shared().isValid())
    {
        std::puts("SKIPPED: no GPU");
        return;
    }

    constexpr auto wallDistance = 10.f;
    constexpr auto tolerance = 0.05f;
    constexpr auto rowsWithAllDirections = 4;

    for (const auto& place: places)
    {
        const auto firstRow = rowOfFloor(wallDistance - place.fromWall);
        auto mean = RowMean {};

        for (auto row = 0; row < rowsWithAllDirections; ++row)
        {
            const auto ofRow = meanOfRow(firstRow + row, place.fromWall);
            mean.occlusion += ofRow.occlusion / (float) rowsWithAllDirections;
            mean.keptLight += ofRow.keptLight / (float) rowsWithAllDirections;
        }

        std::printf("%.2f m: occlusion %.3f, kept light %.3f\n",
                    place.fromWall,
                    mean.occlusion,
                    mean.keptLight);

        // It changes by a tenth within a quarter of a pixel.
        check(std::abs(mean.occlusion - place.occlusion)
              < std::max(tolerance, 0.08f * place.occlusion));
        check(std::abs(mean.keptLight - place.keptLight) < tolerance);
    }
};

auto tLonePlane = test("ContactShade/leavesALonePlaneAsItIs") = withContacts(
    [](int samples)
    {
        struct Plane
        {
            Vec3 place;
            Vec3 normal;
        };

        for (const auto& plane: {Plane {{}, upwards},
                                 Plane {{0.f, 0.f, -2.f}, south},
                                 Plane {{0.f, 0.f, -60.f}, {0.6f, 0.f, 0.8f}},
                                 Plane {{4.f, 0.f, 0.f}, west}})
        {
            auto view = ProbeView {samples, 320, 180};
            view.addPlane(plane.place, plane.normal);

            const auto probes = view.probes();
            auto changed = 0;

            for (auto pixel = 0; pixel < probes.size(); ++pixel)
            {
                const auto& probe = probes[pixel];

                if (probe.shaded == 1.f && probe.occlusion == 0.f)
                    continue;

                ++changed;
                std::printf("%d samples, pixel %d, %d: occlusion %.4f, shows %.4f\n",
                            samples,
                            pixel % view.width,
                            pixel / view.width,
                            probe.occlusion,
                            probe.shaded);
            }

            check(changed == 0);
        }
    });

auto tNoGrain = test("ContactShade/hasNoGrainFromEdgeToEdgeOfThePicture") =
    withContacts(
        [](int samples)
        {
            constexpr auto width = 320;
            constexpr auto height = 180;
            constexpr auto oneShade = 1.f / 255.f;

            auto view = ProbeView {samples, width, height};
            view.addPlane({}, upwards);
            view.addPlane({0.f, 0.f, -4.f}, south);

            const auto probes = view.probes();
            auto mostUneven = 0.f;
            auto mostUnevenAlone = 0.f;
            auto darkest = 1.f;

            for (auto y = 0; y < height; ++y)
            {
                for (auto x = 1; x < width; ++x)
                {
                    const auto& probe = probes[y * width + x];
                    const auto& neighbour = probes[y * width + x - 1];

                    darkest = std::min(darkest, probe.shaded);
                    mostUneven = std::max(mostUneven,
                                          std::abs(probe.shaded - neighbour.shaded));
                    mostUnevenAlone =
                        std::max(mostUnevenAlone,
                                 std::abs(probe.keptLight - neighbour.keptLight));
                }
            }

            std::printf(
                "%d samples: neighbours differ by %.4f, %.4f before the blur\n",
                samples,
                mostUneven,
                mostUnevenAlone);

            check(darkest < 0.8f);
            check(mostUnevenAlone > 5.f * oneShade);
            check(mostUneven < oneShade);
        });

auto tNoHalo = test("ContactShade/castsNoneOnAWallFarBehind") = withContacts(
    [](int samples)
    {
        constexpr auto width = 320;
        constexpr auto height = 180;
        constexpr auto wallDistance = 12.f;

        auto view = ProbeView {samples, width, height};
        view.addPlane({0.f, 0.f, -wallDistance}, south);
        view.renderer.add(boxAt({0.f, eyeHeight, -4.f}, 0.5f, Color::white()));

        const auto probes = view.probes();
        auto dark = 0;

        for (const auto& probe: probes)
            dark += probe.shaded < 0.98f;

        check(dark == 0);
    });
} // namespace ContactShadeTests
