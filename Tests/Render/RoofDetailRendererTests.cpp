#include "Offscreen.h"

#include <blendiny/Render/RoofDetailRenderer.h>

#include <cmath>

using namespace nano;

namespace RoofDetailRendererTests
{
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
constexpr auto red = Color {1.f, 0.f, 0.f, 1.f};
constexpr auto metreHigh = 1.f;
constexpr auto trianglesOfBox = 12;

// Two metres long and one high, with the roof north of it.
ParapetInstance parapetAt(const Vec3& foot)
{
    return {.from = {foot.x - 1.f, foot.z},
            .to = {foot.x + 1.f, foot.z},
            .roofHeight = foot.y,
            .colourAndHeight =
                eacp::GPU::UNorm8x4::fromFloats(1.f, 0.f, 0.f, metreHigh)};
}

RoofDetails openParapetAt(const Vec3& foot)
{
    auto details = RoofDetails {};
    details.openParapets.add(parapetAt(foot));
    return details;
}

RoofDetails tankAt(const Vec3& centre)
{
    auto details = RoofDetails {};
    details.waterTanks = boxAt(centre, 1.f, red);
    return details;
}

// What parapetAt() should look like.
Mesh boxLikeParapetAt(const Vec3& foot)
{
    auto mesh = boxAt({}, 1.f, red);
    mesh.bounds = {};

    for (auto& vertex: mesh.vertices)
    {
        auto [x, y, z] = vertex.position;
        vertex.position = foot
                          + Vec3 {x,
                                  (y + 1.f) * 0.5f * metreHigh,
                                  (z - 1.f) * 0.5f * parapetThickness};
        mesh.bounds.include(vertex.position);
    }

    return mesh;
}

struct RoofDetailView final : eacp::GPU::GPUView
{
    explicit RoofDetailView(int samples)
        : details(samples)
        , meshes(samples)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});
    }

    void render(eacp::GPU::Frame& frame) override
    {
        {
            auto pass = scene.beginPass(frame, {});
            meshes.draw(pass, viewProjection);
            details.draw(pass, viewProjection);
        }

        scene.present(frame);
    }

    // Shows a square of that many metres at the target.
    Image imageOf(const Vec3& target,
                  const Vec3& eye,
                  float metresAcross,
                  const Vec3& up = upwards)
    {
        constexpr auto nearDistance = 0.09f;
        const auto distance = length(target - eye);
        const auto fieldOfView = 2.f * std::atan(metresAcross * 0.5f / distance);

        details.setEye(eye);
        viewProjection = Mat4::perspectiveReversedZ(1.f, fieldOfView, nearDistance)
                         * Mat4::lookAt(eye, target, up);

        auto image = renderToImage(1.f);
        check(image.isValid());
        return image;
    }

    RoofDetailRenderer details;
    MeshRenderer meshes;
    SceneTarget scene;
    Mat4 viewProjection;
};

std::function<void()> onRoofGpu(void (*body)(RoofDetailView&))
{
    return [body]
    {
        if (!eacp::GPU::Device::shared().isValid())
        {
            std::puts("SKIPPED: no GPU");
            return;
        }

        for (auto samples: {1, 4})
        {
            auto view = RoofDetailView {samples};
            body(view);
        }
    };
}

int countDifferent(const Image& a, const Image& b)
{
    constexpr auto tolerance = 0.02f;
    auto count = 0;

    for (auto y = 0; y < imageSize; ++y)
        for (auto x = 0; x < imageSize; ++x)
            count += !eacp::Testing::isNearColor(a.at(x, y), b.at(x, y), tolerance);

    return count;
}

int countRedInMiddleColumn(const Image& image)
{
    auto count = 0;

    for (auto y = 0; y < imageSize; ++y)
        count += isRed(image.at(middle, y));

    return count;
}
} // namespace

auto tClosed = test("RoofDetailRenderer/anOpenParapetLooksLikeABox") = onRoofGpu(
    [](RoofDetailView& view)
    {
        constexpr auto foot = Vec3 {3.f, 10.f, -7.f};
        const auto target = foot + Vec3 {0.f, 0.5f, 0.f};

        auto box = RoofDetailView {view.scene.sampleCount()};
        box.meshes.add(boxLikeParapetAt(foot));
        view.details.add(openParapetAt(foot));

        for (auto side: {Vec3 {0.4f, 0.8f, 2.f},
                         Vec3 {-0.4f, 0.8f, -2.f},
                         Vec3 {2.f, 0.8f, 0.4f},
                         Vec3 {-2.f, 0.8f, -0.4f}})
        {
            const auto eye = target + side;
            const auto image = view.imageOf(target, eye, 3.f);

            check(countRedInMiddleColumn(image) > 0);
            check(countDifferent(image, box.imageOf(target, eye, 3.f)) == 0);
        }
    });

auto tJoined = test("RoofDetailRenderer/joinedParapetsLeaveOutTheirEnds") =
    onRoofGpu(
        [](RoofDetailView& view)
        {
            auto details = RoofDetails {};
            details.joinedParapets.add(parapetAt({}));
            details.joinedParapets.add(parapetAt({2.f, 0.f, 0.f}));
            details.openParapets.add(parapetAt({4.f, 0.f, 0.f}));
            view.details.add(details);

            view.imageOf({}, {0.f, 1.f, 10.f}, 20.f);
            check(view.details.lastDrawn().meshes == 1);
            check(view.details.lastDrawn().triangles == 2 * 6 + 10);
        });

auto tCloser = test("RoofDetailRenderer/distanceIsToTheNearestPointOfATile") = []
{
    const auto bounds = Bounds {{0.f, 0.f, 0.f}, {160.f, 30.f, 160.f}};

    check(isCloserThan(1.f, bounds, {80.f, 10.f, 80.f}));
    check(isCloserThan(101.f, bounds, {260.f, 10.f, 80.f}));
    check(!isCloserThan(99.f, bounds, {260.f, 10.f, 80.f}));
    check(isCloserThan(51.f, bounds, {80.f, 80.f, 80.f}));
    check(!isCloserThan(49.f, bounds, {80.f, 80.f, 80.f}));
};

auto tDistance = test("RoofDetailRenderer/tanksAreDrawnFartherThanParapets") =
    onRoofGpu(
        [](RoofDetailView& view)
        {
            view.details.add(openParapetAt({}));
            view.details.add(tankAt({}));

            auto numDrawnFrom = [&](float distance)
            {
                view.imageOf({}, south * distance, 10.f);
                return view.details.lastDrawn().meshes;
            };

            check(numDrawnFrom(farthestParapet - 5.f) == 2);
            check(numDrawnFrom(farthestParapet + 5.f) == 1);
            check(numDrawnFrom(farthestWaterTank - 5.f) == 1);
            check(numDrawnFrom(farthestWaterTank + 5.f) == 0);
        });

auto tOutsideView = test("RoofDetailRenderer/nothingIsDrawnBehindTheCamera") =
    onRoofGpu(
        [](RoofDetailView& view)
        {
            view.details.add(openParapetAt(south * 20.f));
            view.details.add(tankAt(south * 20.f));
            view.imageOf(north, {}, 1.f);

            check(view.details.lastDrawn().meshes == 0);
        });

auto tShrinks = test("RoofDetailRenderer/parapetsShrinkAwayBeforeTheyAreLeftOut") =
    onRoofGpu(
        [](RoofDetailView& view)
        {
            constexpr auto metresAcross = 2.f;
            constexpr auto fullHeight = imageSize / 2;
            view.details.add(openParapetAt({}));

            auto heightFrom = [&](float distance)
            {
                return countRedInMiddleColumn(
                    view.imageOf({}, south * distance, metresAcross));
            };

            const auto halfway = (parapetShrinkStart + farthestParapet) * 0.5f;

            check(std::abs(heightFrom(parapetShrinkStart - 5.f) - fullHeight) <= 1);
            check(std::abs(heightFrom(halfway) - fullHeight / 2) <= 1);
            check(heightFrom(farthestParapet - 0.5f) <= 1);
        });

auto tShadows = test("RoofDetailRenderer/shadowsAreLeftOutOfCoarseCascades") =
    onRoofGpu(
        [](RoofDetailView& view)
        {
            view.details.add(openParapetAt({0.f, 10.f, -5.f}));
            view.details.add(tankAt({0.f, 10.f, -5.f}));

            struct CastingView final : eacp::GPU::GPUView
            {
                void render(eacp::GPU::Frame& frame) override
                {
                    caster.draw(frame, {}, camera, 1.f, towardsSun);
                    auto pass = frame.beginPass();
                }

                ShadowCaster caster;
                EACPModels::SceneCamera camera;
                Vec3 towardsSun = lightAt({}, 0.f).towardsSun;
            };

            auto casting = CastingView {};
            casting.setSampleCount(1);
            casting.setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});
            casting.camera.eye = upwards * 5.f;
            casting.camera.view =
                Mat4::lookAt(casting.camera.eye, upwards * 5.f + north, upwards);
            casting.camera.verticalFov = std::numbers::pi_v<float> / 3.f;
            casting.caster.addSource(view.details);
            view.details.setEye(casting.camera.eye);
            check(casting.renderToImage(1.f).isValid());

            auto numWithoutParapets = 0;

            for (auto cascade = 0; cascade < casting.caster.cascadeCount();
                 ++cascade)
            {
                const auto texel =
                    casting.caster.shadowMap().getCascade(cascade).texelWorldSize;
                const auto hasParapet = texel <= largestParapetShadowTexel;
                const auto hasTank = texel <= largestTankShadowTexel;
                numWithoutParapets += !hasParapet;

                std::printf("cascade %d: %.2f m a texel\n", cascade, texel);
                check(casting.caster.lastDrawn(cascade).triangles
                      == (hasParapet ? 10 : 0) + (hasTank ? trianglesOfBox : 0));
            }

            check(numWithoutParapets == 1);
        });
} // namespace RoofDetailRendererTests
