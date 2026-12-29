#include "Offscreen.h"

#include <blendiny/Render/CoverRenderer.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace CoverRendererTests
{
using namespace nano;
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
// Greene Street's cover on the asphalt, at the height of the road there.
constexpr auto place = Vec3 {1.255f, 6.25f, -76.44f};
constexpr auto ironRadius = 0.346f;
constexpr auto cutRadius = 0.375f;

const eacp::GPU::MipChain& levels()
{
    static const auto chain = coverPlateLevels();
    return chain;
}

CoverMesh coverAt(const Vec3& middleOfCover, CoverPlate plate = CoverPlate::Electric)
{
    auto cutRadii = std::array<float, 32> {};
    cutRadii.fill(cutRadius);

    auto mesh = CoverMesh {};
    mesh.add({.middle = middleOfCover,
              .plate = plate,
              .radius = ironRadius,
              .turn = 0.f,
              .cutRadii = cutRadii});
    return mesh;
}

struct RoadView final : eacp::GPU::GPUView
{
    explicit RoadView(int samples)
        : ground(samples)
        , covers(samples)
        , scene(samples)
        , plates(levels())
    {
        constexpr auto halfSize = 400.f;

        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});
        ground.setLight(withoutAir(mattDaylight()));
        covers.setLight(withoutAir(mattDaylight()));
        ground.add(boxAt(place - upwards * halfSize, halfSize, Color::white()));
    }

    void render(eacp::GPU::Frame& frame) override
    {
        {
            auto pass = scene.beginPass(frame, {});
            ground.draw(pass, viewProjection);
            covers.draw(pass, viewProjection);
        }

        scene.present(frame);
    }

    Image imageFrom(const Vec3& eye, const Vec3& up, float fieldOfView = 1.f)
    {
        constexpr auto nearDistance = 0.09f;

        viewProjection = Mat4::perspectiveReversedZ(1.f, fieldOfView, nearDistance)
                         * Mat4::lookAt(eye, place, up);

        auto light = withoutAir(mattDaylight());
        light.eye = eye;
        covers.setLight(light);
        ground.setLight(light);

        auto image = renderToImage(1.f);
        check(image.isValid());
        return image;
    }

    Image imageFromAbove() { return imageFrom(place + upwards, north); }

    MeshRenderer ground;
    CoverRenderer covers;
    SceneTarget scene;
    CoverPlateTexture plates;
    Mat4 viewProjection;
};

std::function<void()> onRoad(void (*body)(RoadView&))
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
            auto view = RoadView {samples};
            body(view);
        }
    };
}

int countDarker(const Image& image, const Image& bare)
{
    auto count = 0;

    for (auto y = 0; y < imageSize; ++y)
        for (auto x = 0; x < imageSize; ++x)
            count += image.at(x, y).g < 0.8f * bare.at(x, y).g ? 1 : 0;

    return count;
}
} // namespace

auto tChanges = test("CoverRenderer/coversTheRoad") = onRoad(
    [](RoadView& view)
    {
        auto bare = view.imageFromAbove();
        view.covers.add(coverAt(place));
        check(countDarker(view.imageFromAbove(), bare) == 0);
        check(view.covers.lastDrawn().meshes == 0);

        view.covers.setPlates(view.plates);
        auto covered = view.imageFromAbove();
        check(view.covers.lastDrawn().meshes == 1);

        auto pixelsPerMetre = (float) imageSize / (2.f * std::tan(0.5f));
        auto radius = cutRadius * pixelsPerMetre;
        auto expected = std::numbers::pi_v<float> * radius * radius;
        auto darker = (float) countDarker(covered, bare);
        check(darker > 0.93f * expected);
        check(darker < 1.07f * expected);
        check(eacp::Testing::isNearColor(covered.at(1, 1), bare.at(1, 1), 0.001f));
    });

// Far along the road, where the depths of both are closest.
auto tGrazing = test("CoverRenderer/noRoadShowsThroughAtAShallowAngle") = onRoad(
    [](RoadView& view)
    {
        constexpr auto distance = 60.f;
        constexpr auto narrow = 0.006f;
        auto eye = place + south * distance + upwards * 1.7f;

        auto bare = view.imageFrom(eye, upwards, narrow);
        view.covers.setPlates(view.plates);
        view.covers.add(coverAt(place));
        auto covered = view.imageFrom(eye, upwards, narrow);

        for (auto x = middle - 20; x <= middle + 20; ++x)
            check(covered.at(x, middle).g < 0.8f * bare.at(x, middle).g);
    });

auto tHidden = test("CoverRenderer/kerbsHideIt") = onRoad(
    [](RoadView& view)
    {
        constexpr auto kerbHeight = 0.145f;
        constexpr auto halfSize = 1.f;
        view.ground.add(boxAt(
            place + upwards * (kerbHeight - halfSize), halfSize, Color::white()));
        auto bare = view.imageFromAbove();
        view.covers.setPlates(view.plates);
        view.covers.add(coverAt(place));
        check(countDarker(view.imageFromAbove(), bare) == 0);
    });

auto tPatterns = test("CoverRenderer/platesLookDifferent") = onRoad(
    [](RoadView& view)
    {
        view.covers.setPlates(view.plates);
        view.covers.add(coverAt(place, CoverPlate::Electric));
        auto electric = view.imageFromAbove();

        auto other = RoadView {1};
        other.covers.setPlates(other.plates);
        other.covers.add(coverAt(place, CoverPlate::Sewer));
        auto sewer = other.imageFromAbove();
        auto numDifferent = 0;

        for (auto y = 0; y < imageSize; ++y)
            for (auto x = 0; x < imageSize; ++x)
                numDifferent +=
                    std::abs(electric.at(x, y).g - sewer.at(x, y).g) > 0.05f ? 1 : 0;

        check(numDifferent > 100);
    });
} // namespace CoverRendererTests
