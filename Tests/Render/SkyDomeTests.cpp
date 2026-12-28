#include "Offscreen.h"
#include "SkyPhotos.h"

#include <blendiny/Render/SkyDome.h>

#include <cmath>

using namespace nano;

namespace SkyDomeTests
{
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
// Odd, so that the centre of the middle pixel is the view direction.
constexpr auto skySize = 65;
constexpr auto skyMiddle = skySize / 2;

constexpr auto wideView = std::numbers::pi_v<float> / 3.f;
constexpr auto narrowDegrees = 5.f;
constexpr auto narrowView = narrowDegrees * std::numbers::pi_v<float> / 180.f;

// Unlike any part of the sky, so that a gap in the dome shows.
constexpr auto gapColour = Vec3 {0.f, 4.f, 0.f};

constexpr auto thirtyDegreesUp =
    Vec3 {0.f, 0.5f, -std::numbers::sqrt3_v<float> / 2.f};

enum class DomeDrawn
{
    BeforeGeometry,
    AfterGeometry
};

struct SkyView final : eacp::GPU::GPUView
{
    explicit SkyView(int samples, const SkyPhoto& photo = cloudlessPhoto())
        : renderer(samples)
        , dome(samples, photo)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) skySize, (float) skySize});
    }

    void render(eacp::GPU::Frame& frame) override
    {
        {
            auto pass = scene.beginPass(frame, gapColour);

            if (order == DomeDrawn::BeforeGeometry)
                dome.draw(pass, viewProjection);

            renderer.draw(pass, viewProjection);

            if (order == DomeDrawn::AfterGeometry)
                dome.draw(pass, viewProjection);
        }

        scene.present(frame);
    }

    Image imageLooking(const Vec3& direction, const Vec3& up = upwards)
    {
        constexpr auto nearDistance = 0.09f;

        viewProjection = Mat4::perspectiveReversedZ(1.f, fieldOfView, nearDistance)
                         * Mat4::lookAt(eye, eye + direction, up);

        auto image = renderToImage(1.f);
        nano::check(image.isValid());
        return image;
    }

    Color colourTowards(const Vec3& direction, const Vec3& up = upwards)
    {
        return imageLooking(direction, up).at(skyMiddle, skyMiddle);
    }

    MeshRenderer renderer;
    SkyDome dome;
    SceneTarget scene;
    Vec3 eye;
    float fieldOfView = wideView;
    DomeDrawn order = DomeDrawn::AfterGeometry;
    Mat4 viewProjection;
};

std::function<void()> onSky(void (*body)(SkyView&))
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
            auto view = SkyView {samples};
            body(view);
        }
    };
}

Vec3 towardsSun()
{
    return lightAt({}, 0.f).towardsSun;
}

// A dark sheet with one tilted edge through the middle of the sun.
Mesh sheetOverHalfTheSun()
{
    constexpr auto distance = 1000.f;
    constexpr auto size = 200.f;
    constexpr auto tilt = 0.3f;

    const auto centre = towardsSun() * distance;
    const auto right = normalize(cross(towardsSun(), upwards));
    const auto alongEdge =
        normalize(cross(right, towardsSun()) + right * tilt) * size;
    const auto acrossEdge = normalize(cross(alongEdge, towardsSun())) * size;
    auto mesh = Mesh {};

    const auto corner = [&](const Vec3& place)
    { return mesh.addVertex(place, towardsSun() * -1.f, Color::black()); };

    const auto a = corner(centre - alongEdge);
    const auto b = corner(centre + alongEdge);
    const auto c = corner(centre + alongEdge + acrossEdge);
    const auto d = corner(centre - alongEdge + acrossEdge);

    mesh.addTriangle(a, b, c);
    mesh.addTriangle(a, c, d);
    mesh.addTriangle(a, c, b);
    mesh.addTriangle(a, d, c);
    return mesh;
}

int countPartlyCovered(const Image& image, float withinPixels)
{
    auto count = 0;

    for (auto y = 0; y < image.height(); ++y)
        for (auto x = 0; x < image.width(); ++x)
        {
            const auto shade = image.at(x, y).luminance();
            const auto fromMiddle =
                std::hypot((float) (x - skyMiddle), (float) (y - skyMiddle));

            count += fromMiddle < withinPixels && shade > 0.4f && shade < 0.9f;
        }

    return count;
}

bool isSunDisc(const Color& pixel)
{
    return std::min({pixel.r, pixel.g, pixel.b}) > 0.995f;
}

struct Spot
{
    float x = 0.f;
    float y = 0.f;
    int pixels = 0;
};

Spot sunDiscIn(const Image& image)
{
    auto spot = Spot {};

    for (auto y = 0; y < image.height(); ++y)
        for (auto x = 0; x < image.width(); ++x)
            if (isSunDisc(image.at(x, y)))
            {
                spot.x += (float) x + 0.5f;
                spot.y += (float) y + 0.5f;
                ++spot.pixels;
            }

    if (spot.pixels > 0)
    {
        spot.x /= (float) spot.pixels;
        spot.y /= (float) spot.pixels;
    }

    return spot;
}
} // namespace

auto tDirections = test("SkyDome/coloursMatchTheClearAfternoon") = onSky(
    [](SkyView& view)
    {
        check(shows(view.colourTowards(upwards, north), 0x647ca3));
        check(shows(view.colourTowards(north), 0xa1aab2));
        check(shows(view.colourTowards(south), 0xa7afb6));
        check(shows(view.colourTowards(thirtyDegreesUp), 0x476999));
        check(shows(view.colourTowards(downwards, north), 0x9da6af));
    });

auto tAloft = test("SkyDome/coloursMatchHighAboveTheGround") = onSky(
    [](SkyView& view)
    {
        view.dome.setLight(lightAt({}, 600.f));

        check(shows(view.colourTowards(north), 0x9da6ae));
        check(shows(view.colourTowards(thirtyDegreesUp), 0x406597));
        check(shows(view.colourTowards(downwards, north), 0x97a1a9));
    });

auto tEyeDoesNotMatter = test("SkyDome/looksTheSameFromEverywhere") = onSky(
    [](SkyView& view)
    {
        const auto atOrigin = view.imageLooking(south);
        view.eye = {-3000.f, 600.f, 8000.f};
        const auto farAway = view.imageLooking(south);

        check(eacp::Testing::largestDifference(atOrigin, farAway) <= 1);
    });

auto tSunPlace = test("SkyDome/theSunIsWhereTheLightComesFrom") = onSky(
    [](SkyView& view)
    {
        view.fieldOfView = narrowView;

        constexpr auto aside = Vec3 {0.02f, -0.03f, 0.f};
        const auto spot =
            sunDiscIn(view.imageLooking(normalize(towardsSun() + aside)));
        const auto clip = transformPoint(view.viewProjection, towardsSun() * 1000.f);
        const auto expectedX = (0.5f + 0.5f * clip.x) * skySize;
        const auto expectedY = (0.5f - 0.5f * clip.y) * skySize;

        check(std::abs(expectedX - 0.5f * skySize) > 5.f);
        check(std::abs(expectedY - 0.5f * skySize) > 5.f);
        check(std::abs(spot.x - expectedX) < 0.75f);
        check(std::abs(spot.y - expectedY) < 0.75f);
    });

auto tSunSize = test("SkyDome/theSunIsAboutHalfADegreeWide") = onSky(
    [](SkyView& view)
    {
        view.fieldOfView = narrowView;

        const auto spot = sunDiscIn(view.imageLooking(towardsSun()));
        const auto widthInPixels =
            2.f * std::sqrt((float) spot.pixels / std::numbers::pi_v<float>);
        const auto degrees = widthInPixels * narrowDegrees / skySize;

        check(degrees > 0.5f && degrees < 0.7f);
    });

auto tNoSecondSun = test("SkyDome/theSunShowsOnlyOnItsOwnSide") = onSky(
    [](SkyView& view)
    {
        for (const auto& direction: {towardsSun() * -1.f, north, west})
            check(sunDiscIn(view.imageLooking(direction)).pixels == 0);
    });

auto tCoversNothing = test("SkyDome/neverCoversGeometryInEitherOrder") = onSky(
    [](SkyView& view)
    {
        constexpr auto distance = 3000.f;
        constexpr auto halfSize = 300.f;
        constexpr auto darkerThanTheSky = 0.7f;

        check(view.colourTowards(towardsSun()).luminance() > darkerThanTheSky);

        auto clearAir = lightAt({}, 0.f);
        clearAir.fogDensity = 0.f;
        view.renderer.setLight(clearAir);

        view.renderer.add(
            boxAt(towardsSun() * distance, halfSize, Color::fromRGB(0x202020)));

        const auto after = view.imageLooking(towardsSun());
        view.order = DomeDrawn::BeforeGeometry;
        const auto before = view.imageLooking(towardsSun());

        for (const auto* image: {&after, &before})
            check(image->at(skyMiddle, skyMiddle).luminance() < 0.3f);

        check(eacp::Testing::largestDifference(after, before) == 0);
    });

auto tNoGaps = test("SkyDome/fillsTheWholeFrame") = onSky(
    [](SkyView& view)
    {
        for (const auto& direction: {north, south, west})
            check(eacp::Testing::countPixels(view.imageLooking(direction), &isGreen)
                  == 0);
    });

auto tSunEdges = test("SkyDome/edgesAcrossTheSunAreSmooth") = onSky(
    [](SkyView& view)
    {
        constexpr auto oneDegree = std::numbers::pi_v<float> / 180.f;
        constexpr auto insideTheDisc = 14.f;
        constexpr auto mostRows = 12;

        auto clearAir = lightAt({}, 0.f);
        clearAir.fogDensity = 0.f;
        view.renderer.setLight(clearAir);
        view.renderer.add(sheetOverHalfTheSun());
        view.fieldOfView = oneDegree;

        const auto partlyCovered =
            countPartlyCovered(view.imageLooking(towardsSun()), insideTheDisc);

        if (view.scene.sampleCount() > 1)
            check(partlyCovered >= mostRows);
        else
            check(partlyCovered == 0);
    });

auto tCloudColour = test("SkyDome/cloudsCoverTheSkyButNotTheHorizon") = onSky(
    [](SkyView& view)
    {
        auto cloudy =
            SkyView {view.scene.sampleCount(), skyPhotoOf(cloudTexel, cloudTexel)};

        check(shows(cloudy.colourTowards(thirtyDegreesUp), 0xc8cacf));
        check(shows(cloudy.colourTowards(north), 0xa1aab2));
        check(shows(cloudy.colourTowards(downwards, north), 0x9da6af));
    });

auto tCloudPlace = test("SkyDome/cloudsAreWhereThePhotoHasThem") = onSky(
    [](SkyView& view)
    {
        const auto samples = view.scene.sampleCount();
        auto cloudy = SkyView {samples, skyPhotoOf(cloudTexel, cloudTexel)};
        auto cloudyInTheWest = SkyView {samples, skyPhotoOf(clearTexel, cloudTexel)};

        const auto highInTheWest = normalize(west + upwards * 0.5f);
        const auto highInTheEast = normalize(west * -1.f + upwards * 0.5f);

        // The sides of the photo meet in the west of the sky. The camera leans, so
        // that this line crosses the blocks of pixels that share derivatives.
        const auto leaning = normalize(upwards + south * 0.4f);

        check(eacp::Testing::largestDifference(
                  cloudyInTheWest.imageLooking(highInTheWest, leaning),
                  cloudy.imageLooking(highInTheWest, leaning))
              <= 1);
        check(eacp::Testing::largestDifference(
                  cloudyInTheWest.imageLooking(highInTheEast),
                  view.imageLooking(highInTheEast))
              <= 1);
        check(eacp::Testing::largestDifference(cloudy.imageLooking(highInTheEast),
                                               view.imageLooking(highInTheEast))
              > 50);
    });
} // namespace SkyDomeTests
