#include "Offscreen.h"

#include <initializer_list>

using namespace nano;

namespace MeshRendererTests
{
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
// The nearest byte to a linear albedo of one half.
const auto halfReflecting = Color::fromRGB(0xbcbcbc);

struct BoxFaces
{
    Color up;
    Color facingNorth;
    Color facingSouth;
    Color facingEast;
};

BoxFaces facesOfBox(OffscreenView& view, const Color& colour)
{
    view.renderer.add(boxAt({}, 1.f, colour));

    auto centreLooking = [&](const Vec3& direction, const Vec3& up = upwards)
    {
        return view.imageLooking(direction, direction * -5.f, up).at(middle, middle);
    };

    return {.up = centreLooking(downwards, north),
            .facingNorth = centreLooking(south),
            .facingSouth = centreLooking(north),
            .facingEast = centreLooking(west)};
}

// Fills the image with the top of a box, seen from straight above it.
Image roofFromAbove(OffscreenView& view, float distance)
{
    const auto halfSize = distance;
    view.renderer.add(boxAt({0.f, -halfSize, 0.f}, halfSize, halfReflecting));
    return view.imageLooking(downwards, {0.f, distance, 0.f}, north);
}

} // namespace

auto tBoxAppears = test("MeshRenderer/aBoxAppearsWhereItIs") = onGpu(
    [](OffscreenView& view)
    {
        view.renderer.add(boxAt({0.f, 0.f, -10.f}, 2.f, Color::red()));
        const auto image = view.imageLooking(north);

        check(isRed(image.at(middle, middle)));
        check(isUntouched(image.at(4, middle)));
        check(isUntouched(image.at(imageSize - 4, middle)));
        check(isUntouched(image.at(middle, 4)));
        check(isUntouched(image.at(middle, imageSize - 4)));
    });

auto tNotMirrored = test("MeshRenderer/plusXIsRightAndPlusYIsUpLookingAlongMinusZ") =
    onGpu(
        [](OffscreenView& view)
        {
            view.renderer.add(boxAt({3.f, 0.f, -10.f}, 1.f, Color::red()));
            view.renderer.add(boxAt({0.f, 3.f, -10.f}, 1.f, Color::green()));
            const auto image = view.imageLooking(north);

            constexpr auto right = middle + 18;
            constexpr auto left = middle - 18;
            constexpr auto above = middle - 18;
            constexpr auto below = middle + 18;

            check(isRed(image.at(right, middle)));
            check(isUntouched(image.at(left, middle)));
            check(isGreen(image.at(middle, above)));
            check(isUntouched(image.at(middle, below)));
        });

auto tNearHidesFar = test("MeshRenderer/aNearerBoxHidesAFartherOneInEitherOrder") =
    onGpu(
        [](OffscreenView& view)
        {
            const auto nearBox = boxAt({0.f, 0.f, -10.f}, 1.f, Color::green());
            const auto farBox = boxAt({0.f, 0.f, -20.f}, 4.f, Color::red());

            auto farFirst = OffscreenView {view.scene.sampleCount()};
            farFirst.renderer.add(farBox);
            farFirst.renderer.add(nearBox);

            view.renderer.add(nearBox);
            view.renderer.add(farBox);

            for (auto* each: {&view, &farFirst})
            {
                const auto image = each->imageLooking(north);
                check(isGreen(image.at(middle, middle)));
                check(isRed(image.at(middle + 8, middle)));
            }
        });

auto tDistantDepth =
    test("MeshRenderer/depthStillSeparatesAMetreAtTwentyKilometres") = onGpu(
        [](OffscreenView& view)
        {
            constexpr auto distance = 20000.f;
            constexpr auto halfSize = 4000.f;

            const auto nearBox =
                boxAt({0.f, 0.f, -distance}, halfSize, Color::green());
            const auto farBox =
                boxAt({0.f, 0.f, -distance - 1.f}, halfSize, Color::red());

            auto farFirst = OffscreenView {view.scene.sampleCount()};
            farFirst.renderer.add(farBox);
            farFirst.renderer.add(nearBox);

            view.renderer.add(nearBox);
            view.renderer.add(farBox);

            for (auto* each: {&view, &farFirst})
                each->renderer.setLight(withoutAir(mattDaylight()));

            check(isGreen(view.imageLooking(north).at(middle, middle)));
            check(isGreen(farFirst.imageLooking(north).at(middle, middle)));
        });

auto tEdgeOn = test("MeshRenderer/landSeenEdgeOnKeepsToTheColoursOfItsCorners") =
    onGpu(
        [](OffscreenView& view)
        {
            const auto dark = Color::fromRGB(0x303030);

            auto palest = OffscreenView {view.scene.sampleCount()};
            palest.renderer.add(flatLandToTheNorth(halfReflecting, halfReflecting));

            auto darkFar = OffscreenView {view.scene.sampleCount()};
            darkFar.renderer.add(flatLandToTheNorth(halfReflecting, dark));
            view.renderer.add(flatLandToTheNorth(dark, halfReflecting));

            for (auto* each: {&view, &darkFar, &palest})
                each->renderer.setLight(withoutAir(mattDaylight()));

            checkNoneOutshines(palest, {&view, &darkFar});
        });

auto tInsideCulled = test("MeshRenderer/facesSeenFromInsideAreCulled") = onGpu(
    [](OffscreenView& view)
    {
        view.renderer.add(boxAt({}, 5.f, Color::red()));
        check(isUntouched(view.imageLooking(north).at(middle, middle)));
        check(view.renderer.lastDrawn().meshes == 1);

        view.renderer.add(boxAt({}, 5.f, Color::white(), Facing::Inwards));
        check(!isUntouched(view.imageLooking(north).at(middle, middle)));
    });

auto tSunlit = test("MeshRenderer/greyFacesLookAsTheyDoOnAClearAfternoon") = onGpu(
    [](OffscreenView& view)
    {
        const auto faces = facesOfBox(view, halfReflecting);

        check(shows(faces.up, 0xd6d3d1));
        check(shows(faces.facingSouth, 0xcbc6c0));
        check(shows(faces.facingEast, 0x6a6a70));
        check(shows(faces.facingNorth, 0x6a6a70));
    });

auto tPlaced = test("MeshRenderer/aPlacedMeshIsLitAndCulledWhereItIsPut") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto quarterTurn = std::numbers::pi_v<float> * 0.5f;
        const auto aside = Vec3 {300.f, 0.f, 40.f};

        view.renderer.add(boxAt({}, 1.f, halfReflecting));
        view.renderer.setPlacement(Mat4::translation(aside)
                                   * Mat4::rotationY(quarterTurn));

        auto centreLooking = [&](const Vec3& direction)
        {
            return view.imageLooking(direction, aside + direction * -5.f)
                .at(middle, middle);
        };

        check(shows(centreLooking(north), 0xcbc6c0));
        check(shows(centreLooking(south), 0x6a6a70));
        check(shows(centreLooking(west), 0x6a6a70));
        check(view.renderer.lastDrawn().meshes == 1);

        view.imageLooking(north, {0.f, 0.f, 5.f});
        check(view.renderer.lastDrawn().meshes == 0);
    });

auto tPlacedFade = test("MeshRenderer/aPlacedMeshFadesByWhereItIsPut") = onGpu(
    [](OffscreenView& view)
    {
        const auto eye = Vec3 {-3000.f, 600.f, 8000.f};

        for (auto distance: {20.f, 6000.f})
        {
            const auto place = eye + north * distance;
            const auto halfSize = distance * 0.25f;

            auto placed = OffscreenView {view.scene.sampleCount()};
            placed.renderer.add(boxAt({}, halfSize, halfReflecting));
            placed.renderer.setPlacement(Mat4::translation(place));

            auto builtThere = OffscreenView {view.scene.sampleCount()};
            builtThere.renderer.add(boxAt(place, halfSize, halfReflecting));

            for (auto* each: {&placed, &builtThere})
                each->renderer.setLight(lightAt(eye, eye.y));

            check(
                eacp::Testing::largestDifference(placed.imageLooking(north, eye),
                                                 builtThere.imageLooking(north, eye))
                <= 1);
        }
    });

auto tSkyOnly = test("MeshRenderer/withoutTheSunOnlyTheSkyLightsAFace") = onGpu(
    [](OffscreenView& view)
    {
        auto light = lightAt({}, 0.f);
        light.sunIntensity = 0.f;
        view.renderer.setLight(light);

        const auto faces = facesOfBox(view, halfReflecting);

        check(shows(faces.up, 0x5f7086));
        check(shows(faces.facingSouth, 0x6a6a70));
    });

auto tColour = test("MeshRenderer/vertexColoursAreDecodedFromSrgb") = onGpu(
    [](OffscreenView& view)
    {
        const auto faces = facesOfBox(view, Color::fromRGB(0x4080c0));

        check(shows(faces.facingSouth, 0x458dc0));
        check(shows(faces.facingNorth, 0x00386f));
    });

auto tFogNear = test("MeshRenderer/aRoofAKilometreAwayIsPartlyFogged") = onGpu(
    [](OffscreenView& view)
    {
        const auto image = roofFromAbove(view, 1000.f);
        check(shows(image.at(middle, middle), 0xcdcbca));
    });

auto tFogFar = test("MeshRenderer/aRoofTwoKilometresAwayIsMostlyFogged") = onGpu(
    [](OffscreenView& view)
    {
        const auto image = roofFromAbove(view, 2000.f);
        check(shows(image.at(middle, middle), 0xafb2b6));
    });

auto tFogDepth = test("MeshRenderer/fogFollowsTheViewAxisNotTheDistance") = onGpu(
    [](OffscreenView& view)
    {
        const auto image = roofFromAbove(view, 2000.f);
        check(shows(image.at(1, 1), 0xafb2b6));
        check(shows(image.at(imageSize - 2, middle), 0xafb2b6));
    });

auto tFogClimbing = test("MeshRenderer/hazeThinsAsTheCameraClimbs") = onGpu(
    [](OffscreenView& view)
    {
        view.renderer.add(boxAt({0.f, 0.f, -3000.f}, 1000.f, Color::black()));

        auto hazeAt = [&](float height)
        {
            auto light = lightAt({}, height);
            light.fogColour = lightAt({}, 0.f).fogColour;
            view.renderer.setLight(light);
            return view.imageLooking(north).at(middle, middle).luminance();
        };

        auto below = hazeAt(1.65f);

        for (auto height: {50.f, 100.f, 250.f, 600.f})
        {
            const auto haze = hazeAt(height);
            check(haze > 0.f);
            check(haze < below - 0.01f);
            below = haze;
        }
    });

auto tCounts = test("MeshRenderer/onlyMeshesInViewAreCounted") = onGpu(
    [](OffscreenView& view)
    {
        view.renderer.add(boxAt({0.f, 0.f, -10.f}, 1.f, Color::red()));
        view.renderer.add(boxAt({0.f, 0.f, 10.f}, 1.f, Color::red()));
        view.renderer.add(boxAt({500.f, 0.f, -10.f}, 1.f, Color::red()));

        view.imageLooking(north);
        check(view.renderer.meshCount() == 3);
        check(view.renderer.lastDrawn().meshes == 1);
        check(view.renderer.lastDrawn().triangles == 12);
    });

auto tWideMeshBehind = test("MeshRenderer/aWideMeshBehindTheCameraIsNotDrawn") =
    onGpu(
        [](OffscreenView& view)
        {
            view.renderer.add(boxAt({0.f, 0.f, 1010.f}, 1000.f, Color::red()));

            check(isUntouched(view.imageLooking(north).at(middle, middle)));
            check(view.renderer.lastDrawn().meshes == 0);
            check(view.renderer.lastDrawn().triangles == 0);
        });

auto tBytes = test("MeshRenderer/gpuBytesCoverVerticesAndIndices") = onGpu(
    [](OffscreenView& view)
    {
        check(view.renderer.gpuBytes() == 0);

        view.renderer.add({});
        check(view.renderer.meshCount() == 0);

        const auto box = boxAt({}, 1.f, Color::red());
        const auto vertexBytes =
            (std::int64_t) sizeof(MeshVertex) * box.vertices.size();

        // Indices take 16 bits each when the vertices are few enough.
        const auto indexBytes =
            (std::int64_t) sizeof(std::uint16_t) * box.indices.size();

        view.renderer.add(box);
        check(view.renderer.gpuBytes() == vertexBytes + indexBytes);
    });
} // namespace MeshRendererTests
