#include "Offscreen.h"

#include <blendiny/Render/GroundCover.h>
#include <blendiny/Render/ShadowCaster.h>

#include <cmath>

using namespace nano;

namespace MetalShaderTests
{
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
constexpr auto pi = std::numbers::pi_v<float>;
constexpr auto fieldOfView = pi / 3.f;
constexpr auto eye = Vec3 {0.f, 0.f, 3.f};

const auto steel = Color::fromRGB(0xb9b9b8);
const auto towardsSun = lightAt({}, 0.f).towardsSun;

Mesh ballOf(const Color& colour)
{
    constexpr auto numRings = 48;
    constexpr auto numSides = 96;
    auto mesh = Mesh {};

    for (auto ring = 0; ring <= numRings; ++ring)
        for (auto side = 0; side <= numSides; ++side)
        {
            const auto down = pi * (float) ring / (float) numRings;
            const auto around = 2.f * pi * (float) side / (float) numSides;
            const auto normal = Vec3 {std::sin(down) * std::sin(around),
                                      std::cos(down),
                                      std::sin(down) * std::cos(around)};
            mesh.addVertex(normal, normal, colour);
        }

    for (auto ring = 0; ring < numRings; ++ring)
        for (auto side = 0; side < numSides; ++side)
        {
            const auto above = (std::uint32_t) (ring * (numSides + 1) + side);
            const auto below = above + numSides + 1;
            mesh.addTriangle(above, below, below + 1);
            mesh.addTriangle(above, below + 1, above + 1);
        }

    return mesh;
}

enum class Sun
{
    Shining,
    Hidden
};

struct BallView final : eacp::GPU::GPUView
{
    BallView(int samples, const Color& colour, Sun sunToUse)
        : meshes(samples)
        , scene(samples)
        , sun(sunToUse)
    {
        constexpr auto towardsRoof = 20.f;
        constexpr auto halfRoof = 5.f;

        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});

        auto light = withoutAir(lightAt({}, 0.f));
        light.eye = eye;
        meshes.setLight(light);
        meshes.add(ballOf(colour));

        if (sun == Sun::Hidden)
            meshes.add(boxAt(towardsSun * towardsRoof, halfRoof, Color::white()));

        camera.eye = eye;
        camera.view = Mat4::lookAt(eye, {}, upwards);
        camera.verticalFov = fieldOfView;
    }

    void render(eacp::GPU::Frame& frame) override
    {
        constexpr auto aspectRatio = 1.f;
        constexpr auto nearDistance = 0.09f;

        caster.draw(frame,
                    {.meshes = meshes.shadowCasters(), .walls = {}},
                    camera,
                    aspectRatio,
                    towardsSun);
        meshes.setShadow(caster);

        {
            auto pass = scene.beginPass(frame, {});
            meshes.draw(
                pass,
                Mat4::perspectiveReversedZ(aspectRatio, fieldOfView, nearDistance)
                    * camera.view);
        }

        scene.present(frame);
    }

    // Where the ball mirrors light that comes from this direction.
    Color mirroring(const Vec3& direction)
    {
        auto normal = normalize(direction);

        for (auto step = 0; step < 20; ++step)
            normal = normalize(normalize(direction) + normalize(eye - normal));

        const auto perMetre =
            (float) middle / ((eye.z - normal.z) * std::tan(fieldOfView * 0.5f));

        if (!image.isValid())
            image = renderToImage(1.f);

        check(image.isValid());
        return image.at(middle + (int) std::floor(normal.x * perMetre),
                        middle - 1 - (int) std::floor(normal.y * perMetre));
    }

    ShadowCaster caster;
    MeshRenderer meshes;
    SceneTarget scene;
    EACPModels::SceneCamera camera;
    Sun sun;
    Image image;
};

constexpr auto justAboveTheHorizon = Vec3 {0.6f, 0.15f, 0.8f};
constexpr auto city = Vec3 {0.4f, -0.9f, 0.3f};

std::function<void()> withSamples(void (*body)(int samples))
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
} // namespace

auto tShiny = test("MetalShader/aSteelBallMirrorsSkyCityAndSun") = withSamples(
    [](int samples)
    {
        auto ball =
            BallView {samples, covered(steel, GroundCover::Metal), Sun::Shining};
        auto matt = BallView {samples, steel, Sun::Shining};

        const auto sky = ball.mirroring(justAboveTheHorizon).luminance();
        check(sky > 1.5f * ball.mirroring(city).luminance());

        const auto glare = ball.mirroring(towardsSun).luminance();
        check(glare > sky);
        check(glare > matt.mirroring(towardsSun).luminance() + 0.1f);
    });

auto tShaded = test("MetalShader/inTheShadeOnlyTheSunIsGone") = withSamples(
    [](int samples)
    {
        const auto metal = covered(steel, GroundCover::Metal);
        auto lit = BallView {samples, metal, Sun::Shining};
        auto shaded = BallView {samples, metal, Sun::Hidden};
        auto shadedMatt = BallView {samples, steel, Sun::Hidden};

        check(shaded.mirroring(towardsSun).luminance()
              < lit.mirroring(towardsSun).luminance() - 0.2f);

        const auto sky = shaded.mirroring(justAboveTheHorizon).luminance();
        check(sky > 1.5f * shaded.mirroring(city).luminance());
        check(sky > shadedMatt.mirroring(justAboveTheHorizon).luminance());
    });

auto tTinted = test("MetalShader/theVerticesColourTintsTheReflection") = withSamples(
    [](int samples)
    {
        const auto copper = Color::fromRGB(0xb87350);
        auto ball =
            BallView {samples, covered(copper, GroundCover::Metal), Sun::Hidden};
        const auto sky = ball.mirroring(justAboveTheHorizon);

        check(sky.r > sky.g && sky.g > sky.b);
    });

auto tMetalEdgeOn =
    test("MetalShader/steelSeenEdgeOnKeepsToTheColoursOfItsCorners") = withSamples(
        [](int samples)
        {
            const auto pale = covered(Color::fromRGB(0xbcbcbc), GroundCover::Metal);
            const auto dark = covered(Color::fromRGB(0x303030), GroundCover::Metal);

            auto palest = OffscreenView {samples};
            palest.renderer.add(flatLandToTheNorth(pale, pale));

            auto darkNear = OffscreenView {samples};
            darkNear.renderer.add(flatLandToTheNorth(dark, pale));

            auto darkFar = OffscreenView {samples};
            darkFar.renderer.add(flatLandToTheNorth(pale, dark));

            for (auto* each: {&palest, &darkNear, &darkFar})
                each->renderer.setLight(withoutAir(mattDaylight()));

            checkNoneOutshines(palest, {&darkNear, &darkFar});
        });

auto tMixed = test("MetalShader/leavesTheRestOfItsMeshAlone") = withSamples(
    [](int samples)
    {
        const auto left = Vec3 {-1.5f, 0.f, -5.f};
        const auto right = Vec3 {1.5f, 0.f, -5.f};

        auto imageOf = [&](const Color& rightColour)
        {
            auto view = OffscreenView {samples};
            auto mesh = boxAt(right, 1.f, rightColour);

            const auto plain = boxAt(left, 1.f, steel);
            const auto first = (std::uint32_t) mesh.vertices.size();

            for (const auto& vertex: plain.vertices)
                mesh.vertices.add(vertex);

            for (auto index: plain.indices)
                mesh.indices.add(first + index);

            mesh.bounds.include(plain.bounds);
            view.renderer.add(mesh);

            auto image = view.imageLooking(north);
            check(view.renderer.lastDrawn().meshes == 1);
            check(view.renderer.lastDrawn().triangles == 24);
            return image;
        };

        const auto matt = imageOf(steel);
        const auto mixed = imageOf(covered(steel, GroundCover::Metal));
        auto numChanged = 0;

        for (auto y = 0; y < imageSize; ++y)
            for (auto x = 0; x < imageSize; ++x)
            {
                const auto isSame = eacp::Testing::isNearColor(
                    matt.at(x, y), mixed.at(x, y), 0.001f);
                check(isSame || x > middle);
                numChanged += !isSame;
            }

        check(numChanged > 100);
    });
} // namespace MetalShaderTests
