#include "Offscreen.h"

#include <blendiny/Render/CarRenderer.h>

#include <array>

using namespace nano;

namespace CarShadowTests
{
using namespace RenderTests;
using namespace blendiny::Render;
using namespace blendiny::Traffic;

namespace
{
const auto towardsSun = lightAt({}, 0.f).towardsSun;
const auto awayFromSun = normalize(Vec3 {-towardsSun.x, 0.f, -towardsSun.z});
constexpr auto shadowLengthPerHeight = 0.787f;

constexpr auto largestShadeShare = 0.6f;

enum class CarStorage
{
    Moving,
    Parked
};

struct CarShadowView final : eacp::GPU::GPUView
{
    explicit CarShadowView(int samples)
        : ground(samples)
        , cars(samples)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});

        auto light = mattDaylight();
        light.fogDensity = 0.f;
        ground.setLight(light);
        cars.setLight(light);

        constexpr auto halfWidth = 500.f;
        ground.add(
            boxAt(downwards * halfWidth, halfWidth, Color::fromRGB(0xbcbcbc)));
        caster.addSource(cars);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        constexpr auto aspectRatio = 1.f;
        cars.setEye(camera.eye);

        if (hasShadows)
        {
            caster.draw(frame,
                        {.meshes = ground.shadowCasters(), .walls = {}},
                        camera,
                        aspectRatio,
                        towardsSun);
            ground.setShadow(caster);
            cars.setShadow(caster);
        }

        {
            const auto viewProjection =
                Mat4::perspectiveReversedZ(aspectRatio, camera.verticalFov, 0.09f)
                * camera.view;
            auto pass = scene.beginPass(frame, {});
            ground.draw(pass, viewProjection);
            cars.draw(pass, viewProjection);
        }

        scene.present(frame);
    }

    Image imageFromAbove(const Vec3& place, float height)
    {
        camera.eye = place + upwards * height;
        camera.view = Mat4::lookAt(camera.eye, place, north);
        camera.verticalFov = std::numbers::pi_v<float> / 6.f;

        auto image = renderToImage(1.f);
        check(image.isValid());
        return image;
    }

    float brightnessAt(const Vec3& place)
    {
        const auto pixel = imageFromAbove(place, 10.f).at(middle, middle);
        return pixel.r + pixel.g + pixel.b;
    }

    ShadowCaster caster;
    MeshRenderer ground;
    CarRenderer cars;
    SceneTarget scene;
    EACPModels::SceneCamera camera;
    bool hasShadows = true;
};

std::function<void()> withCarShadows(void (*body)(CarShadowView&))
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
            auto view = CarShadowView {samples};
            body(view);
        }
    };
}

CarInstance whiteVanAt(const Vec3& place, const Vec3& forward)
{
    auto van = VehicleAppearance {};
    van.kind.shell = VehicleShell::Van;
    van.kind.paint = {0xe7, 0xe7, 0xe3};
    van.position = {place.x, place.z};
    van.height = place.y;
    van.forward = {forward.x, forward.z};
    return CarInstance::from(van, CarLamps::Off);
}

// Its side faces the sun.
CarInstance vanAcrossTheSunAt(const Vec3& place)
{
    return whiteVanAt(place, cross(upwards, awayFromSun));
}

void setCars(CarRenderer& cars,
             CarStorage storage,
             std::span<const CarInstance> instances)
{
    cars.setMovingCars({});
    cars.setParkedCars({});

    if (storage == CarStorage::Moving)
        cars.setMovingCars(instances);
    else
        cars.setParkedCars({&instances, 1});
}
} // namespace

auto tCarCasts = test("CarShadows/movingAndParkedCarsShadeTheRoadAwayFromTheSun") =
    withCarShadows(
        [](CarShadowView& view)
        {
            const auto van = vanAcrossTheSunAt({});
            const auto besideTheVan = awayFromSun * 1.8f;
            const auto open = view.brightnessAt(besideTheVan);

            for (auto storage: {CarStorage::Moving, CarStorage::Parked})
            {
                setCars(view.cars, storage, {&van, 1});
                check(view.brightnessAt(besideTheVan) < largestShadeShare * open);
                check(view.brightnessAt(besideTheVan * -1.f) > 0.99f * open);

                const auto beyondTheShadow = awayFromSun * 4.f;
                check(view.brightnessAt(beyondTheShadow) > 0.99f * open);
            }
        });

auto tCarMissingShadow = test("CarShadows/aMissingParkedCarCastsNone") =
    withCarShadows(
        [](CarShadowView& view)
        {
            const auto van = vanAcrossTheSunAt({});
            const auto besideTheVan = awayFromSun * 1.8f;
            const auto open = view.brightnessAt(besideTheVan);
            setCars(view.cars, CarStorage::Parked, {&van, 1});

            view.cars.setMissingParkedCars(std::array {0});
            check(view.brightnessAt(besideTheVan) > 0.99f * open);

            view.cars.setMissingParkedCars({});
            check(view.brightnessAt(besideTheVan) < largestShadeShare * open);
        });

auto tCarReceives = test("CarShadows/aCarUnderATowerIsInItsShade") = withCarShadows(
    [](CarShadowView& view)
    {
        constexpr auto blockHeight = 60.f;
        const auto inTheShade = awayFromSun * (blockHeight * shadowLengthPerHeight);
        const auto inTheOpen = inTheShade * -1.f;
        const auto vans =
            std::array {vanAcrossTheSunAt(inTheShade), vanAcrossTheSunAt(inTheOpen)};

        view.ground.add(
            boxAt(upwards * blockHeight, 10.f, Color::fromRGB(0xbcbcbc)));
        view.cars.setMovingCars(vans);

        // The tone curve brings bright paint in the sun and in shade together.
        constexpr auto largestShareOfWhite = 0.75f;
        check(view.brightnessAt(inTheShade)
              < largestShareOfWhite * view.brightnessAt(inTheOpen));
    });

auto tCarAcne = test("CarShadows/aSunlitRoofDoesNotShadeItself") = withCarShadows(
    [](CarShadowView& view)
    {
        const auto van = vanAcrossTheSunAt({});
        view.cars.setMovingCars({&van, 1});

        const auto roofsFrom = [&]
        {
            auto roofs = eacp::Vector<Color> {};

            for (auto height: {5.f, 20.f, 60.f})
                roofs.add(view.imageFromAbove({}, height).at(middle, middle));

            return roofs;
        };

        view.hasShadows = false;
        const auto unshadowed = roofsFrom();

        view.hasShadows = true;
        const auto shadowed = roofsFrom();

        for (auto index = 0; index < shadowed.size(); ++index)
            check(eacp::Testing::isNearColor(
                shadowed[index], unshadowed[index], 0.005f));
    });

auto tCarShadowFade = test("CarShadows/carsBeyondTheFadeCastNothing") =
    withCarShadows(
        [](CarShadowView& view)
        {
            const auto trianglesCast = [&](float height)
            {
                view.imageFromAbove({}, height);
                auto triangles = std::int64_t {0};

                for (auto index = 0; index < view.caster.cascadeCount(); ++index)
                    triangles += view.caster.lastDrawn(index).triangles;

                return triangles;
            };

            const auto van = vanAcrossTheSunAt({});
            const auto nearWithout = trianglesCast(100.f);
            const auto farWithout = trianglesCast(carFadeEnd + 1.f);

            view.cars.setMovingCars({&van, 1});
            check(trianglesCast(100.f) > nearWithout);
            check(trianglesCast(carFadeEnd + 1.f) == farWithout);
        });
} // namespace CarShadowTests
