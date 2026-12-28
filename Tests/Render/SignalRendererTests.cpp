#include "Offscreen.h"

#include <blendiny/Render/SignalRenderer.h>

#include <array>
#include <cmath>
#include <string>

using namespace nano;

namespace SignalRendererTests
{
using namespace RenderTests;
using namespace blendiny::Render;
using namespace blendiny::Traffic;
using eacp::Vector;

namespace
{
using Posts = Vector<SignalInstance>;

constexpr auto viewSize = 256;
constexpr auto viewMiddle = viewSize / 2;

// The yellow lamp of a head on a bracket.
constexpr auto lampHeight = 3.973f;
constexpr auto betweenLamps = 0.327f;

struct SignalView final : eacp::GPU::GPUView
{
    explicit SignalView(int samples)
        : ground(samples)
        , signals(samples)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) viewSize, (float) viewSize});
        shadowCaster.addSource(signals);
    }

    void setTiles(const Vector<Posts>& tiles)
    {
        auto spans = Vector<std::span<const SignalInstance>> {};

        for (const auto& tile: tiles)
            spans.add({tile.data(), (std::size_t) tile.size()});

        signals.setPosts(spans);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        auto light = lightAt({}, 0.f);
        light.eye = camera.eye;
        ground.setLight(light);
        signals.setLight(light);
        signals.setEye(camera.eye);

        if (hasShadows)
        {
            shadowCaster.draw(frame,
                              {.meshes = ground.shadowCasters(), .walls = {}},
                              camera,
                              1.f,
                              lightAt({}, 0.f).towardsSun);
            ground.setShadow(shadowCaster);
            signals.setShadow(shadowCaster);
        }

        {
            constexpr auto blueSky = Vec3 {0.1f, 0.2f, 1.f};
            const auto viewProjection =
                Mat4::perspectiveReversedZ(1.f, camera.verticalFov, 0.09f)
                * camera.view;
            auto pass = scene.beginPass(frame, blueSky);
            ground.draw(pass, viewProjection);
            signals.draw(pass, viewProjection);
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
    SignalRenderer signals;
    ShadowCaster shadowCaster;
    SceneTarget scene;
    EACPModels::SceneCamera camera;
    bool hasShadows = false;
};

std::function<void()> withSignalView(void (*body)(SignalView& view))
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
            auto view = SignalView {samples};
            body(view);
        }
    };
}

SignalPost postWith(const Vec3& foot, const Vector<SignalHead>& heads)
{
    auto post = SignalPost {};
    post.foot = foot;
    post.heads = heads;
    return post;
}

enum class Seen
{
    Dark,
    Red,
    Yellow,
    Green,
    Other
};

Seen lampSeenAt(const Image& image, int x, int y)
{
    const auto pixel = image.at(x, y);
    const auto [red, green, blue] = std::array {pixel.r, pixel.g, pixel.b};

    if (std::max({red, green, blue}) < 0.35f)
        return Seen::Dark;

    if (red > 0.8f && green < 0.6f * red)
        return Seen::Red;

    if (red > 0.8f && green > 0.6f * red && blue < 0.7f * green)
        return Seen::Yellow;

    if (green > 0.8f && red < 0.8f * green)
        return Seen::Green;

    return Seen::Other;
}

bool isSignalSky(const Image& image, const Color& pixel)
{
    return eacp::Testing::isNearColor(pixel, image.at(0, 0), 0.01f);
}

int drawnPixels(const Image& image)
{
    auto count = 0;

    for (auto y = 0; y < viewSize; ++y)
        for (auto x = 0; x < viewSize; ++x)
            count += !isSignalSky(image, image.at(x, y));

    return count;
}

constexpr auto uptownHead = SignalHead {.axis = StreetAxis::Uptown};
constexpr auto crosstownHead = SignalHead {.axis = StreetAxis::Crosstown};
} // namespace

auto tSignalLit = test("SignalRenderer/theLitLampFollowsTheClockAtEveryBoundary") =
    withSignalView(
        [](SignalView& view)
        {
            constexpr auto visible = 4.f;
            constexpr auto pixelsPerMetre = viewSize / visible;
            constexpr auto apart = 1.f;

            view.setTiles(
                {{SignalInstance::from(
                      postWith({-apart, 0.f, 0.f}, {crosstownHead})),
                  SignalInstance::from(postWith({apart, 0.f, 0.f}, {uptownHead}))}});

            struct Change
            {
                double seconds;
                Seen crosstown;
                Seen uptown;
            };

            constexpr auto changes =
                std::array {Change {0.0, Seen::Green, Seen::Red},
                            Change {38.0, Seen::Yellow, Seen::Red},
                            Change {42.0, Seen::Red, Seen::Red},
                            Change {44.0, Seen::Red, Seen::Green},
                            Change {82.0, Seen::Red, Seen::Yellow},
                            Change {86.0, Seen::Red, Seen::Red}};

            auto checkAt = [&](double seconds, const Change& expected)
            {
                view.signals.setPhase(signalPhaseAt(seconds));
                const auto image = view.imageOf(
                    {0.f, lampHeight, 0.f}, {0.f, lampHeight, 30.f}, visible);

                for (auto side: {-1, 1})
                {
                    const auto lit = side < 0 ? expected.crosstown : expected.uptown;
                    const auto x =
                        viewMiddle + (int) ((float) side * apart * pixelsPerMetre);
                    const auto step = (int) (betweenLamps * pixelsPerMetre);

                    auto expectLamp = [&](int row, Seen colour)
                    {
                        const auto seen =
                            lampSeenAt(image, x, viewMiddle + row * step);
                        check(seen == (lit == colour ? colour : Seen::Dark));
                    };

                    expectLamp(-1, Seen::Red);
                    expectLamp(0, Seen::Yellow);
                    expectLamp(1, Seen::Green);
                }
            };

            for (auto index = 0; index < (int) changes.size(); ++index)
            {
                const auto& before =
                    changes[(index + changes.size() - 1) % changes.size()];

                checkAt(changes[index].seconds - 0.001, before);
                checkAt(changes[index].seconds, changes[index]);
            }
        });

auto tSignalFar = test("SignalRenderer/aLitLampIsSeenFromSixtyMetres") =
    withSignalView(
        [](SignalView& view)
        {
            // What a 1080 pixel high view with a 60 degree lens shows there.
            constexpr auto visible = 69.f * viewSize / 1080.f;
            view.setTiles({{SignalInstance::from(postWith({}, {uptownHead}))}});

            auto redPixels = [&](SignalPhase phase)
            {
                view.signals.setPhase(phase);
                const auto image = view.imageOf(
                    {0.f, lampHeight, 0.f}, {0.f, lampHeight, 60.f}, visible);
                auto count = 0;

                for (auto y = 0; y < viewSize; ++y)
                    for (auto x = 0; x < viewSize; ++x)
                        count += lampSeenAt(image, x, y) == Seen::Red;

                return count;
            };

            check(redPixels(SignalPhase::CrosstownGreen) >= 6);
            check(redPixels(SignalPhase::UptownGreen) == 0);
        });

auto tSignalBack = test("SignalRenderer/aHeadShowsNothingToTheTrafficBehindIt") =
    withSignalView(
        [](SignalView& view)
        {
            view.setTiles({{SignalInstance::from(postWith({}, {uptownHead}))}});
            const auto image =
                view.imageOf({0.f, lampHeight, 0.f}, {0.f, lampHeight, -30.f}, 2.f);

            for (auto y = 0; y < viewSize; ++y)
                for (auto x = 0; x < viewSize; ++x)
                    check(lampSeenAt(image, x, y) != Seen::Red);
        });

auto tSignalPlace = test("SignalRenderer/headsHangWhereTheirPostSays") =
    withSignalView(
        [](SignalView& view)
        {
            constexpr auto visible = 20.f;
            constexpr auto pixelsPerMetre = viewSize / visible;
            constexpr auto eastwards = std::numbers::pi_v<float> / 2.f;

            auto post = postWith({}, {{.yaw = eastwards, .reach = 6.f}});
            post.arm = MastArm {.forward = 1.078f, .lift = 0.2f};
            view.setTiles({{SignalInstance::from(post)}});

            const auto image = view.imageOf({}, {0.f, 200.f, 0.f}, visible, north);

            auto isDrawn = [&](float x, float z)
            {
                return !isSignalSky(
                    image,
                    image.at(viewMiddle + (int) (x * pixelsPerMetre),
                             viewMiddle + (int) (z * pixelsPerMetre)));
            };

            check(isDrawn(1.2f, -6.18f));
            check(isDrawn(0.54f, -3.f));
            check(!isDrawn(1.15f, 6.f));
            check(!isDrawn(-1.15f, -6.f));

            const auto fromTheEast =
                view.imageOf({0.f, 5.3f, -6.f}, {30.f, 5.3f, -6.f}, 3.f);
            check(!isSignalSky(fromTheEast, fromTheEast.at(viewMiddle, viewMiddle)));
        });

auto tSignalBare = test("SignalRenderer/aPoleWithoutHeadsIsOnlyAPole") =
    withSignalView(
        [](SignalView& view)
        {
            view.setTiles({{SignalInstance::from(postWith({}, {}))}});
            const auto image = view.imageOf({0.f, 3.f, 0.f}, {0.f, 3.f, 30.f}, 8.f);

            for (auto y = 0; y < viewSize; ++y)
                for (auto x = 0; x < viewSize; ++x)
                    if (std::abs(x - viewMiddle) > 8)
                        check(isSignalSky(image, image.at(x, y)));

            check(drawnPixels(image) > 300);
        });

auto tSignalFade = test("SignalRenderer/signalsDissolveBeforeTheyDisappear") =
    withSignalView(
        [](SignalView& view)
        {
            view.setTiles({{SignalInstance::from(postWith({}, {uptownHead}))}});

            auto pixelsAt = [&](float distance)
            {
                return drawnPixels(
                    view.imageOf({0.f, 3.f, 0.f}, {0.f, 3.f, distance}, 7.f));
            };

            const auto whole = pixelsAt(signalFadeStart - 1.f);
            const auto half = pixelsAt(0.5f * (signalFadeStart + signalFadeEnd));
            check(whole > 500);
            check(std::abs((float) half / (float) whole - 0.5f) < 0.12f);
            check(pixelsAt(signalFadeEnd + 1.f) == 0);
        });

auto tSignalCalls = test("SignalRenderer/neighbouringTilesTakeOneDrawCall") =
    withSignalView(
        [](SignalView& view)
        {
            auto tiles = Vector<Posts> {};

            for (auto x: {-20.f, 0.f, 20.f, 5000.f, 30.f})
            {
                auto& tile = tiles.create();

                for (auto z = 0; z < 10; ++z)
                    tile.add(SignalInstance::from(
                        postWith({x, 0.f, (float) z * -8.f}, {uptownHead})));
            }

            view.setTiles(tiles);
            view.imageOf({}, {0.f, 40.f, 150.f}, 200.f);

            check(view.signals.postCount() == 50);
            check(view.signals.lastDrawn().posts == 40);
            check(view.signals.lastDrawn().drawCalls == 2);

            view.imageOf({0.f, 0.f, 1000.f}, {0.f, 40.f, 500.f}, 200.f);
            check(view.signals.lastDrawn().drawCalls == 0);
        });

auto tSignalBytes = test("SignalRenderer/aSignalTakes28BytesOnTheGpu") =
    withSignalView(
        [](SignalView& view)
        {
            const auto shape = view.signals.gpuBytes();
            const auto post = SignalInstance::from(postWith({}, {uptownHead}));
            view.setTiles({{post, post}});

            check(view.signals.gpuBytes() == shape + 2 * 28);
            check(shape < 60'000);
        });

auto tSignalShadow = test("SignalRenderer/aHeadCastsAShadow") = withSignalView(
    [](SignalView& view)
    {
        constexpr auto halfWidth = 500.f;
        view.hasShadows = true;
        view.ground.add(
            boxAt(downwards * halfWidth, halfWidth, Color::fromRGB(0xbcbcbc)));

        const auto towardsSun = lightAt({}, 0.f).towardsSun;
        const auto place =
            Vec3 {-towardsSun.x, 0.f, -towardsSun.z} * (lampHeight / towardsSun.y);

        auto brightness = [&]
        {
            const auto image =
                view.imageOf(place, place + Vec3 {0.f, 3.f, 0.f}, 1.f, north);
            const auto pixel = image.at(viewMiddle, viewMiddle);
            return pixel.r + pixel.g + pixel.b;
        };

        const auto open = brightness();
        view.setTiles({{SignalInstance::from(postWith({}, {uptownHead}))}});
        check(brightness() < 0.7f * open);
    });
} // namespace SignalRendererTests
