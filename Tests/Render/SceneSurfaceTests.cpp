#include "Offscreen.h"

#include <blendiny/Render/SceneSurface.h>

#include <EACPModelsBlocks/Program/FullscreenTriangle.h>

#include <cmath>
#include <initializer_list>
#include <optional>

using namespace nano;

namespace SceneSurfaceTests
{
using namespace RenderTests;

using blendiny::Render::Lens;
using blendiny::Render::SceneSurface;
using eacp::GPU::TextureDescriptor;
using EACPModels::SceneCamera;

constexpr auto width = 96;
constexpr auto height = 64;

constexpr auto writtenFormat = eacp::GPU::TextureFormat::RGBA32Float;

enum class Shown
{
    position,
    normal
};

// Writes the position or the normal of every pixel as it is.
struct SurfaceShader final : EACPModels::Blocks::ComposedProgram
{
    SurfaceShader() { compile(); }

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override
    {
        EACP_GPU_FIELDS(visitor, normalShare)
        surface.visit(visitor);
    }

    void define() override
    {
        using namespace eacp::GPU;
        using EACPModels::Blocks::FullscreenCornerVertex;

        auto corner = vertexInput(&FullscreenCornerVertex::position);
        setPosition(float4(corner, 0.f, 1.f));

        auto pixel = fragmentCoordinate().xy();
        auto position = surface.positionAt(pixel);
        auto normal = surface.facingAt(pixel, position).normal;

        setFragment(float4(select(normalShare > 0.5f, normal, position), 1.f));
    }

    eacp::GPU::Uniform<eacp::GPU::Float> normalShare;
    SceneSurface surface;
};

struct Texel
{
    Vec3 value;
    float unused = 0.f;
};

using Texels = eacp::Vector<Texel>;

eacp::GPU::Texture makeOnDevice(const TextureDescriptor& descriptor)
{
    return eacp::GPU::Device::shared().makeTexture(descriptor, nullptr);
}

struct SurfaceView final : eacp::GPU::GPUView
{
    explicit SurfaceView(int samples,
                         Lens lens = Lens::on,
                         SceneTarget::MakeTexture makeTexture = makeOnDevice)
        : renderer(samples)
        , scene(samples, lens, std::move(makeTexture))
        , written(makeOnDevice({.width = width,
                                .height = height,
                                .format = writtenFormat,
                                .renderTarget = true}))
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) width, (float) height});
        renderer.setLight(mattDaylight());

        auto pipeline = eacp::GPU::RenderPipelineDescriptor {};
        pipeline.colorFormat = eacp::GPU::pixelFormatFor(writtenFormat);
        shader.setVertices(EACPModels::Blocks::fullscreenCorners);
        shader.prepare(pipeline);

        camera.nearPlane = 0.09f;
        camera.verticalFov = std::numbers::pi_v<float> / 3.f;
        lookFrom({}, north);
    }

    void lookFrom(const Vec3& eye, const Vec3& direction)
    {
        camera.eye = eye;
        camera.view = Mat4::lookAt(eye, eye + direction, upwards);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        const auto pixels = frame.pixelSize();
        const auto projection = Mat4::perspectiveReversedZ(
            pixels.x / pixels.y, camera.verticalFov, camera.nearPlane);

        {
            auto pass = scene.beginPass(frame, {});
            renderer.draw(pass, projection * camera.view);
        }

        if (writes)
        {
            auto pass = frame.beginPass(written);

            if (const auto* drawn = scene.sceneWithDepth())
            {
                shader.normalShare = *writes == Shown::normal ? 1.f : 0.f;
                shader.surface.set(*drawn, camera);
                pass.draw(shader);
            }
        }

        scene.present(frame, camera, mattDaylight());
    }

    Image imageNow()
    {
        auto image = renderToImage(1.f);
        check(image.isValid());
        return image;
    }

    Texels texelsOf(Shown shown)
    {
        writes = shown;
        imageNow();
        writes.reset();

        auto texels = Texels {};
        texels.resize(width * height);
        written.read(texels.data());
        return texels;
    }

    MeshRenderer renderer;
    SceneTarget scene;
    SceneCamera camera;
    SurfaceShader shader;
    eacp::GPU::Texture written;
    std::optional<Shown> writes;
};

std::function<void()> onSurface(void (*body)(int samples))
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

struct Plane
{
    Vec3 place;
    Vec3 normal;
};

Mesh meshOf(const Plane& plane, float halfSize)
{
    auto mesh = Mesh {};
    const auto aside = std::abs(plane.normal.x) < 0.9f ? Vec3 {1.f, 0.f, 0.f}
                                                       : Vec3 {0.f, 1.f, 0.f};

    addBoxFace(mesh,
               plane.place - plane.normal * halfSize,
               halfSize,
               plane.normal,
               normalize(cross(plane.normal, aside)),
               Color::white());

    return mesh;
}

Vec3 inView(const SceneCamera& camera, const Vec3& worldDirection)
{
    return transformDirection(camera.view, worldDirection);
}

// Whichever sample of the pixel the depth is from.
bool isSeenInPixel(const SceneCamera& camera, const Vec3& position, int x, int y)
{
    constexpr auto halfPixel = 0.51f;
    const auto halfHeight = std::tan(camera.verticalFov / 2.f);
    const auto right = position.x / (-position.z * halfHeight * width / height);
    const auto up = position.y / (-position.z * halfHeight);
    const auto seenX = (right + 1.f) / 2.f * width;
    const auto seenY = (1.f - up) / 2.f * height;

    return std::abs(seenX - ((float) x + 0.5f)) < halfPixel
           && std::abs(seenY - ((float) y + 0.5f)) < halfPixel;
}

// To a thousandth of its distance from the eye.
bool liesOnPlane(const SceneCamera& camera, const Plane& plane, const Vec3& position)
{
    const auto normal = inView(camera, plane.normal);
    const auto place = inView(camera, plane.place - camera.eye);
    const auto expectedShare = dot(place, normal) / dot(position, normal);

    return std::abs(expectedShare - 1.f) < 0.001f;
}

// Checks every pixel from `firstRow` down.
void checkPlane(SurfaceView& view, const Plane& plane, int firstRow = 0)
{
    constexpr auto normalTolerance = 0.01f;
    const auto positions = view.texelsOf(Shown::position);
    const auto normals = view.texelsOf(Shown::normal);
    const auto normal = inView(view.camera, plane.normal);
    auto wrongPositions = 0;
    auto wrongNormals = 0;

    for (auto y = firstRow; y < height; ++y)
        for (auto x = 0; x < width; ++x)
        {
            const auto& position = positions[y * width + x].value;
            const auto& found = normals[y * width + x].value;

            wrongPositions += !isSeenInPixel(view.camera, position, x, y)
                              || !liesOnPlane(view.camera, plane, position);
            wrongNormals += !(length(found - normal) < normalTolerance);
        }

    check(wrongPositions == 0);
    check(wrongNormals == 0);
}

auto tPlanes = test("SceneSurface/findsPlanesNearAndFar") = onSurface(
    [](int samples)
    {
        const auto eye = Vec3 {3.f, 20.f, -5.f};
        const auto looking = normalize(Vec3 {0.4f, -0.2f, -1.f});

        for (auto distance: {0.5f, 20.f, 1500.f})
            for (const auto& lean: {Vec3 {},
                                    Vec3 {0.6f, 0.f, 0.f},
                                    Vec3 {0.f, 0.6f, 0.f},
                                    Vec3 {-0.3f, -0.4f, 0.2f}})
            {
                const auto plane =
                    Plane {eye + looking * distance, normalize(lean - looking)};
                auto view = SurfaceView {samples};
                view.lookFrom(eye, looking);
                view.renderer.add(meshOf(plane, distance * 10.f));

                checkPlane(view, plane);
            }
    });

auto tGround = test("SceneSurface/findsGroundSeenAtAShallowAngle") = onSurface(
    [](int samples)
    {
        constexpr auto firstRowOfGround = height / 2 + 2;
        constexpr auto lastRowOfSky = height / 2 - 2;

        const auto ground = Plane {{}, upwards};
        auto view = SurfaceView {samples};
        view.lookFrom({0.f, 1.7f, 0.f}, north);
        view.renderer.add(meshOf(ground, 3000.f));

        checkPlane(view, ground, firstRowOfGround);

        const auto positions = view.texelsOf(Shown::position);
        const auto normals = view.texelsOf(Shown::normal);

        for (auto y: {0, lastRowOfSky})
            for (auto x: {0, width / 2, width - 1})
            {
                const auto distance = -positions[y * width + x].value.z;
                check(std::abs(distance - SceneSurface::farthestDistance) < 0.1f);
            }

        check(length(normals[width / 2].value - south) < 0.01f);
    });

bool looksTheSame(const Image& first, const Image& second)
{
    auto isSame =
        first.width() == second.width() && first.height() == second.height();

    for (auto y = 0; isSame && y < first.height(); ++y)
        for (auto x = 0; isSame && x < first.width(); ++x)
            isSame =
                eacp::Testing::isNearColor(first.at(x, y), second.at(x, y), 0.001f);

    return isSame;
}

void showABox(SurfaceView& view)
{
    view.lookFrom({1.f, 2.f, 4.f}, normalize(Vec3 {-0.2f, -0.4f, -1.f}));
    view.renderer.add(boxAt({}, 1.f, {0.8f, 0.4f, 0.2f}));
}

auto tKeptDepth = test("SceneTarget/keepsItsDepthOnlyForTheLens") = onSurface(
    [](int samples)
    {
        auto without = SurfaceView {samples, Lens::off};
        auto through = SurfaceView {samples, Lens::on};
        showABox(without);
        showABox(through);

        check(!looksTheSame(without.imageNow(), through.imageNow()));
        check(without.scene.sceneWithDepth() == nullptr);
        check(through.scene.sceneWithDepth() != nullptr);
    });

auto tNoDepth = test("SceneTarget/doesWithoutTheLensWhereDepthIsUnreadable") =
    onSurface(
        [](int samples)
        {
            auto refusals = 0;

            auto refusesReadableDepth = [&](const TextureDescriptor& descriptor)
            {
                auto possible = descriptor;

                if (descriptor.sampleableDepth)
                {
                    ++refusals;
                    possible.width = 0;
                }

                return makeOnDevice(possible);
            };

            auto without = SurfaceView {samples, Lens::off};
            auto refused = SurfaceView {samples, Lens::on, refusesReadableDepth};
            showABox(without);
            showABox(refused);

            check(looksTheSame(without.imageNow(), refused.imageNow()));
            check(refused.scene.sceneWithDepth() == nullptr);

            for (auto* view: {&without, &refused})
                view->setBounds({0.f, 0.f, 2.f * width, (float) height});

            check(looksTheSame(without.imageNow(), refused.imageNow()));
            check(refusals == 1);
        });
} // namespace SceneSurfaceTests
