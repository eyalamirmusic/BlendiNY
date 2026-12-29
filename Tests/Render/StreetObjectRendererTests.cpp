#include "Offscreen.h"

#include <blendiny/Render/StreetObjectRenderer.h>

#include <array>
#include <cmath>
#include <numbers>

using namespace nano;

namespace StreetObjectRendererTests
{
using namespace RenderTests;
using namespace blendiny::Render;
using eacp::Vector;

namespace
{
using Objects = Vector<StreetObject>;

constexpr auto viewSize = 256;
constexpr auto viewMiddle = viewSize / 2;

struct StreetObjectView final : eacp::GPU::GPUView
{
    explicit StreetObjectView(int samples)
        : ground(samples)
        , objects(samples)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) viewSize, (float) viewSize});
        shadowCaster.addSource(objects);
    }

    void setTiles(const Vector<Objects>& tiles)
    {
        objects.setObjects(std::span {tiles});
    }

    void render(eacp::GPU::Frame& frame) override
    {
        objects.setEye(camera.eye);

        if (hasShadows)
        {
            shadowCaster.draw(frame,
                              {.meshes = ground.shadowCasters(), .walls = {}},
                              camera,
                              1.f,
                              lightAt({}, 0.f).towardsSun);
            ground.setShadow(shadowCaster);
            objects.setShadow(shadowCaster);
        }

        {
            constexpr auto blueSky = Vec3 {0.1f, 0.2f, 1.f};
            const auto viewProjection =
                Mat4::perspectiveReversedZ(1.f, camera.verticalFov, 0.09f)
                * camera.view;
            auto pass = scene.beginPass(frame, blueSky);
            ground.draw(pass, viewProjection);
            objects.draw(pass, viewProjection);
        }

        scene.present(frame);
    }

    // `visibleHeight` is in metres, at the target.
    Image imageOf(const Vec3& target,
                  const Vec3& eye,
                  float visibleHeight,
                  const Vec3& up = upwards)
    {
        camera.eye = eye;
        camera.view = Mat4::lookAt(eye, target, up);
        camera.verticalFov =
            2.f * std::atan(0.5f * visibleHeight / length(target - eye));

        auto image = renderToImage(1.f);
        check(image.isValid());
        return image;
    }

    MeshRenderer ground;
    StreetObjectRenderer objects;
    ShadowCaster shadowCaster;
    SceneTarget scene;
    EACPModels::SceneCamera camera;
    bool hasShadows = false;
};

std::function<void()> withStreetObjectView(void (*body)(StreetObjectView& view))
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
            auto view = StreetObjectView {samples};
            body(view);
        }
    };
}

bool isObjectDrawnAt(const Image& image, int x, int y)
{
    return !eacp::Testing::isNearColor(image.at(x, y), image.at(0, 0), 0.01f);
}

int objectPixels(const Image& image)
{
    auto count = 0;

    for (auto y = 0; y < viewSize; ++y)
        for (auto x = 0; x < viewSize; ++x)
            count += isObjectDrawnAt(image, x, y);

    return count;
}
} // namespace

auto tObjectYaw = test("StreetObjectRenderer/aLampsArmPointsAlongItsYaw") =
    withStreetObjectView(
        [](StreetObjectView& view)
        {
            constexpr auto visible = 10.f;
            constexpr auto pixelsPerMetre = viewSize / visible;
            constexpr auto pi = std::numbers::pi_v<float>;

            struct Case
            {
                float yaw;
                float x;
                float z;
            };

            // As three.js turns them: yaw 0 is south, and a quarter turn is east.
            for (auto [yaw, x, z]: {Case {0.f, 0.f, 1.f},
                                    Case {pi / 2.f, 1.f, 0.f},
                                    Case {pi, 0.f, -1.f},
                                    Case {-pi / 2.f, -1.f, 0.f}})
            {
                view.setTiles({{{.shape = StreetObjectShape::Lamp, .yaw = yaw}}});
                const auto image =
                    view.imageOf({}, {0.f, 300.f, 0.f}, visible, north);

                const auto isDrawn = [&](float reach)
                {
                    return isObjectDrawnAt(
                        image,
                        viewMiddle + (int) (x * reach * pixelsPerMetre),
                        viewMiddle + (int) (z * reach * pixelsPerMetre));
                };

                check(isDrawn(lampArmReach));
                check(isDrawn(2.f));
                check(!isDrawn(-lampArmReach));
                check(!isDrawn(-1.f));
            }
        });

auto tObjectFeet = test("StreetObjectRenderer/everyObjectStandsAtItsOwnFoot") =
    withStreetObjectView(
        [](StreetObjectView& view)
        {
            constexpr auto visible = 10.f;
            constexpr auto pixelsPerMetre = viewSize / visible;
            constexpr auto places = std::array {-3.f, 0.f, 3.f};
            auto hydrants = Objects {};

            for (auto x: places)
                hydrants.add(
                    {.shape = StreetObjectShape::Hydrant, .foot = {x, 0.f, 0.f}});

            view.setTiles({hydrants});
            const auto image = view.imageOf({}, {0.f, 30.f, 0.f}, visible, north);

            const auto isDrawnAt = [&](float x)
            {
                return isObjectDrawnAt(
                    image, viewMiddle + (int) (x * pixelsPerMetre), viewMiddle);
            };

            for (auto x: places)
            {
                check(isDrawnAt(x));
                check(!isDrawnAt(x + 1.5f));
            }
        });

auto tObjectSlope = test("StreetObjectRenderer/aBenchFollowsTheSlope") =
    withStreetObjectView(
        [](StreetObjectView& view)
        {
            const auto lowestRowAt = [&](float slope, int x)
            {
                view.setTiles({{{.shape = StreetObjectShape::BacklessBench,
                                 .slopeAlongX = slope}}});
                const auto image =
                    view.imageOf({0.f, 0.3f, 0.f}, {0.f, 0.3f, 30.f}, 3.f);

                for (auto y = viewSize - 1; y >= 0; --y)
                    if (isObjectDrawnAt(image, x, y))
                        return y;

                return 0;
            };

            constexpr auto leftLeg = viewMiddle - 72;
            constexpr auto rightLeg = viewMiddle + 72;

            check(lowestRowAt(0.f, leftLeg) == lowestRowAt(0.f, rightLeg));
            check(lowestRowAt(0.15f, leftLeg) > lowestRowAt(0.15f, rightLeg) + 15);
        });

auto tObjectTint = test("StreetObjectRenderer/theTintColoursAHydrantsBarrel") =
    withStreetObjectView(
        [](StreetObjectView& view)
        {
            view.setTiles(
                {{{.shape = StreetObjectShape::Hydrant, .tint = 0xff0000}}});
            const auto image =
                view.imageOf({0.f, 0.4f, 0.f}, {20.f, 0.4f, 0.f}, 1.2f);

            const auto barrel = image.at(viewMiddle, viewMiddle + 25);
            check(barrel.r > 3.f * barrel.g);

            constexpr auto bonnetRow = viewMiddle - (int) (0.31f * viewSize / 1.2f);
            const auto bonnet = image.at(viewMiddle, bonnetRow);
            check(bonnet.r < 1.5f * bonnet.g);
        });

auto tObjectFade = test("StreetObjectRenderer/objectsDissolveBeforeTheyDisappear") =
    withStreetObjectView(
        [](StreetObjectView& view)
        {
            const auto shapes = makeStreetObjectShapes();

            for (auto shape: {StreetObjectShape::Hydrant, StreetObjectShape::Lamp})
            {
                const auto& part = shapes[shape];
                const auto middle = 0.5f * part.bounds.maximum.y;
                view.setTiles({{{.shape = shape, .tint = 0x808080}}});

                const auto pixelsAt = [&](float share)
                {
                    const auto distance = share * part.fadeEnd();
                    return objectPixels(view.imageOf(
                        {0.f, middle, 0.f}, {0.f, middle, distance}, 3.f * middle));
                };

                const auto whole = pixelsAt(0.8f);
                check(whole > 400);
                check(pixelsAt(0.935f) < whole * 3 / 4);
                check(pixelsAt(0.935f) > whole / 4);
                check(pixelsAt(1.02f) == 0);
            }
        });

auto tObjectCalls = test("StreetObjectRenderer/tilesAreCulledForEachShape") =
    withStreetObjectView(
        [](StreetObjectView& view)
        {
            auto tiles = Vector<Objects> {};

            for (auto x: {-20.f, 0.f, 20.f, 5000.f, 30.f})
            {
                auto& tile = tiles.create();

                for (auto shape:
                     {StreetObjectShape::Hydrant, StreetObjectShape::Lamp})
                    for (auto z = 0; z < 10; ++z)
                        tile.add({.shape = shape, .foot = {x, 0.f, z * -8.f}});
            }

            view.setTiles(tiles);
            view.imageOf({}, {0.f, 20.f, 40.f}, 200.f);
            check(view.objects.objectCount() == 100);
            check(view.objects.lastDrawn().objects == 80);
            check(view.objects.lastDrawn().drawCalls == 4);

            view.imageOf({}, {0.f, 40.f, 200.f}, 200.f);
            check(view.objects.lastDrawn().objects == 40);

            view.imageOf({0.f, 0.f, 1000.f}, {0.f, 40.f, 500.f}, 200.f);
            check(view.objects.lastDrawn().drawCalls == 0);
        });

auto tObjectBytes = test("StreetObjectRenderer/anObjectTakes24BytesOnTheGpu") =
    withStreetObjectView(
        [](StreetObjectView& view)
        {
            const auto shapes = view.objects.gpuBytes();
            view.setTiles({{{}, {}}});
            check(view.objects.gpuBytes() == shapes + 2 * 24);
            check(shapes < 400'000);

            view.setTiles({});
            check(view.objects.gpuBytes() == shapes);
        });

auto tObjectShadow = test("StreetObjectRenderer/aBinCastsAShadow") =
    withStreetObjectView(
        [](StreetObjectView& view)
        {
            constexpr auto halfWidth = 500.f;
            constexpr auto height = 0.6f;
            view.hasShadows = true;
            view.ground.add(
                boxAt(downwards * halfWidth, halfWidth, Color::fromRGB(0xbcbcbc)));

            const auto towardsSun = lightAt({}, 0.f).towardsSun;
            const auto place =
                Vec3 {-towardsSun.x, 0.f, -towardsSun.z} * (height / towardsSun.y);

            const auto brightnessAt = [&](const Vec3& point)
            {
                const auto image =
                    view.imageOf(point, point + Vec3 {0.f, 3.f, 0.f}, 0.4f, north);
                const auto pixel = image.at(viewMiddle, viewMiddle);
                return pixel.r + pixel.g + pixel.b;
            };

            const auto secondFoot = Vec3 {8.f, 0.f, 0.f};
            const auto betweenThem = place + 0.5f * secondFoot;
            const auto open = brightnessAt(place);

            view.setTiles(
                {{{.shape = StreetObjectShape::CompactorBin},
                  {.shape = StreetObjectShape::CompactorBin, .foot = secondFoot}}});
            check(brightnessAt(place) < 0.7f * open);
            check(brightnessAt(place + secondFoot) < 0.7f * open);
            check(brightnessAt(betweenThem) > 0.9f * open);
        });
} // namespace StreetObjectRendererTests
