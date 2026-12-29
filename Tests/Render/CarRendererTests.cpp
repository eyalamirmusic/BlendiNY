#include "Offscreen.h"

#include <blendiny/Render/CarRenderer.h>

#include <eacp/Core/Maths/Constants.h>

#include <array>
#include <cmath>

using namespace nano;

namespace CarRendererTests
{
using namespace RenderTests;
using namespace blendiny::Render;
using namespace blendiny::Traffic;
using eacp::Vector;

namespace
{
using Cars = Vector<CarInstance>;

constexpr auto pictureSize = 256;
constexpr auto pictureMiddle = pictureSize / 2;
constexpr auto eyeDistance = 10.f;

struct CarView final : eacp::GPU::GPUView
{
    explicit CarView(int samples)
        : cars(samples)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) pictureSize, (float) pictureSize});
    }

    void setParked(const Vector<Cars>& tiles)
    {
        auto spans = Vector<std::span<const CarInstance>> {};

        for (const auto& tile: tiles)
            spans.add({tile.data(), (std::size_t) tile.size()});

        cars.setParkedCars(spans);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        cars.setEye(eye);
        cars.setMovingCars({moving.data(), (std::size_t) moving.size()});

        {
            auto pass = scene.beginPass(frame, sky);
            cars.draw(pass, viewProjection);
            cars.drawGlass(pass, viewProjection);
        }

        scene.present(frame);
    }

    // `visibleHeight` is in metres, at the origin.
    Image imageFrom(const Vec3& eyeToUse,
                    float visibleHeight,
                    const Vec3& up = upwards)
    {
        constexpr auto nearDistance = 0.09f;
        const auto fieldOfView =
            2.f * std::atan(0.5f * visibleHeight / length(eyeToUse));

        eye = eyeToUse;
        viewProjection = Mat4::perspectiveReversedZ(1.f, fieldOfView, nearDistance)
                         * Mat4::lookAt(eye, {}, up);

        auto image = renderToImage(1.f);
        check(image.isValid());
        return image;
    }

    CarRenderer cars;
    SceneTarget scene;
    Cars moving;
    Vec3 sky {0.1f, 0.2f, 1.f};
    Mat4 viewProjection;
    Vec3 eye;
};

std::function<void()> withCarView(void (*body)(CarView& view))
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
            auto view = CarView {samples};
            body(view);
        }
    };
}

constexpr auto greenPaint = VehiclePaint {0x20, 0xc0, 0x20};

VehicleAppearance carHeading(blendiny::World::PointXZ forward,
                             VehicleShell shell = VehicleShell::Saloon)
{
    auto car = VehicleAppearance {};
    car.kind.shell = shell;
    car.kind.paint = greenPaint;
    car.forward = forward;
    return car;
}

const auto carHeadingNorth = carHeading({0.f, -1.f});

CarInstance lit(const VehicleAppearance& car)
{
    return CarInstance::from(car, CarLamps::On);
}

struct Extent
{
    bool isEmpty() const { return count == 0; }

    int left = pictureSize;
    int right = -1;
    int top = pictureSize;
    int bottom = -1;
    int count = 0;
};

template <typename Wanted>
Extent extentOf(const Image& image, Wanted&& isWanted)
{
    auto extent = Extent {};

    for (auto y = 0; y < pictureSize; ++y)
    {
        for (auto x = 0; x < pictureSize; ++x)
        {
            if (!isWanted(image.at(x, y)))
                continue;

            extent.left = std::min(extent.left, x);
            extent.right = std::max(extent.right, x);
            extent.top = std::min(extent.top, y);
            extent.bottom = std::max(extent.bottom, y);
            ++extent.count;
        }
    }

    return extent;
}

// Of an image whose corner shows the sky.
bool isSky(const Image& image, const Color& pixel)
{
    return eacp::Testing::isNearColor(pixel, image.at(0, 0), 0.01f);
}

Extent extentOfCar(const Image& image)
{
    return extentOf(image, [&](const Color& pixel) { return !isSky(image, pixel); });
}

bool isBrightRed(const Color& pixel)
{
    return pixel.r > 0.8f && pixel.r > 1.6f * pixel.g;
}

bool isBrightAmber(const Color& pixel)
{
    return pixel.r > 0.85f && pixel.g > 0.5f && pixel.b < 0.7f * pixel.g;
}
} // namespace

auto tCarPlace = test("CarRenderer/aCarStandsAndHeadsAsItsAppearanceSays") =
    withCarView(
        [](CarView& view)
        {
            constexpr auto visible = 12.f;
            constexpr auto pixelsPerMetre = pictureSize / visible;
            constexpr auto tolerance = 5.f;
            constexpr auto whereMirrorsAreNotDrawn = carDetailEnd + 1.f;

            auto car = carHeading({1.f, 0.f});
            car.position = {2.f, -3.f};
            view.moving = {lit(car)};

            const auto extent = extentOfCar(
                view.imageFrom({0.f, whereMirrorsAreNotDrawn, 0.f}, visible, north));
            const auto size = sizeOf(car.kind.shell);

            auto isNear = [](int pixel, float metres)
            {
                return std::abs((float) (pixel - pictureMiddle)
                                - metres * pixelsPerMetre)
                       < tolerance;
            };

            check(isNear(extent.left, 2.f - 0.5f * size.length));
            check(isNear(extent.right, 2.f + 0.5f * size.length));
            check(isNear(extent.top, -3.f - 0.5f * size.width));
            check(isNear(extent.bottom, -3.f + 0.5f * size.width));
        });

auto tCarPlaces = test("CarRenderer/everyCarOfADrawStandsInItsOwnPlace") =
    withCarView(
        [](CarView& view)
        {
            for (auto x: {-4.f, 0.f, 4.f})
            {
                auto car = carHeadingNorth;
                car.position = {x, 0.f};
                view.moving.add(lit(car));
            }

            const auto image = view.imageFrom({0.f, 40.f, 0.f}, 16.f, north);
            constexpr auto pixelsPerMetre = pictureSize / 16;

            for (auto x: {-4, 0, 4})
                check(!isSky(
                    image,
                    image.at(pictureMiddle + x * pixelsPerMetre, pictureMiddle)));

            for (auto x: {-2, 2})
                check(isSky(
                    image,
                    image.at(pictureMiddle + x * pixelsPerMetre, pictureMiddle)));
        });

auto tCarGround = test("CarRenderer/wheelsMeetTheRoadInThePicture") = withCarView(
    [](CarView& view)
    {
        constexpr auto quarterOfAWheelSegment = 0.11f;

        for (auto shell = 0; shell < numVehicleShells; ++shell)
        {
            for (auto turn: {0.f, quarterOfAWheelSegment, 2.f})
            {
                auto car = carHeading({0.f, -1.f}, (VehicleShell) shell);
                car.wheelTurn = turn;
                view.moving = {lit(car)};

                const auto extent =
                    extentOfCar(view.imageFrom({eyeDistance, 0.f, 0.f}, 8.f));

                check(std::abs(extent.bottom + 1 - pictureMiddle) <= 1);
                check(extent.top < pictureMiddle - 40);
            }
        }
    });

auto tCarPitch = test("CarRenderer/aPositivePitchRaisesTheFront") = withCarView(
    [](CarView& view)
    {
        auto topOfTheFront = [&](float pitch)
        {
            auto car = carHeading({0.f, 1.f});
            car.pitch = pitch;
            view.moving = {lit(car)};

            const auto image = view.imageFrom({eyeDistance, 0.f, 0.f}, 8.f);
            const auto nearTheBumper = extentOfCar(image).left + 6;
            auto y = 0;

            while (y < pictureSize && isSky(image, image.at(nearTheBumper, y)))
                ++y;

            return y;
        };

        check(topOfTheFront(0.15f) < topOfTheFront(0.f) - 5);
        check(topOfTheFront(-0.15f) > topOfTheFront(0.f) + 5);
    });

auto tCarPaint = test("CarRenderer/theBodyTakesThePaint") = withCarView(
    [](CarView& view)
    {
        view.moving = {lit(carHeadingNorth)};
        const auto image = view.imageFrom({0.f, eyeDistance, 0.01f}, 6.f, north);
        const auto roof = image.at(pictureMiddle, pictureMiddle);

        check(roof.g > 1.5f * roof.r);
        check(roof.g > 1.5f * roof.b);
    });

auto tCarBrakes = test("CarRenderer/brakeLampsAreLitAtTheRearOnly") = withCarView(
    [](CarView& view)
    {
        constexpr auto behind = Vec3 {0.f, 1.f, eyeDistance};
        constexpr auto ahead = Vec3 {0.f, 1.f, -eyeDistance};

        auto redFrom = [&](const Vec3& eye, bool isBraking)
        {
            auto car = carHeadingNorth;
            car.isBraking = isBraking;
            view.moving = {lit(car)};
            return extentOf(view.imageFrom(eye, 3.f), isBrightRed);
        };

        const auto lamps = redFrom(behind, true);
        check(lamps.left < pictureMiddle - 30);
        check(lamps.right > pictureMiddle + 30);
        check(redFrom(behind, false).isEmpty());
        check(redFrom(ahead, true).isEmpty());
    });

auto tCarIndicators = test("CarRenderer/indicatorsLightTheirOwnSide") = withCarView(
    [](CarView& view)
    {
        auto amberFromBehind = [&](Turn turn)
        {
            auto car = carHeadingNorth;
            car.indicator = turn;
            view.moving = {lit(car)};
            return extentOf(view.imageFrom({0.f, 1.f, eyeDistance}, 3.f),
                            isBrightAmber);
        };

        const auto left = amberFromBehind(Turn::Left);
        const auto right = amberFromBehind(Turn::Right);
        check(!left.isEmpty() && left.right < pictureMiddle);
        check(!right.isEmpty() && right.left > pictureMiddle);
        check(amberFromBehind(Turn::None).isEmpty());
    });

auto tCarHeadLamps = test("CarRenderer/parkedCarsKeepTheirHeadLampsDark") =
    withCarView(
        [](CarView& view)
        {
            auto brightest = [&](CarLamps lamps)
            {
                view.moving = {CarInstance::from(carHeadingNorth, lamps)};
                const auto image = view.imageFrom({0.f, 1.f, -eyeDistance}, 3.f);
                return extentOf(image,
                                [](const Color& pixel)
                                { return pixel.r > 0.8f && pixel.b > 0.8f; })
                    .count;
            };

            check(brightest(CarLamps::On) > 100);
            check(brightest(CarLamps::Off) == 0);
        });

auto tCarSign = test("CarRenderer/onlyTaxisHaveASign") = withCarView(
    [](CarView& view)
    {
        auto topOf = [&](VehicleModel model)
        {
            auto car = carHeading({0.f, -1.f}, VehicleShell::TaxiSuv);
            car.kind.model = model;
            view.moving = {lit(car)};
            return extentOfCar(view.imageFrom({eyeDistance, 0.f, 0.f}, 6.f)).top;
        };

        check(topOf(VehicleModel::Taxi) < topOf(VehicleModel::CompactSuv) - 4);
    });

auto tCarFade = test("CarRenderer/carsDissolveBeforeTheyDisappear") = withCarView(
    [](CarView& view)
    {
        auto pixelsAt = [&](float distance)
        {
            view.moving = {lit(carHeadingNorth)};
            return extentOfCar(view.imageFrom({distance, 0.f, 0.f}, 6.f)).count;
        };

        const auto whole = pixelsAt(carFadeStart - 1.f);
        const auto half = pixelsAt(0.5f * (carFadeStart + carFadeEnd));
        check(whole > 1000);
        check(std::abs((float) half / (float) whole - 0.5f) < 0.1f);

        check(pixelsAt(carFadeEnd + 1.f) == 0);
        check(view.cars.lastDrawn().drawCalls == 0);

        view.setParked({{lit(carHeadingNorth)}});
        view.moving = {};
        check(extentOfCar(view.imageFrom({carFadeEnd + 1.f, 0.f, 0.f}, 6.f))
                  .isEmpty());
        check(view.cars.lastDrawn().parkedCars == 1);
    });

auto tCarDrawCalls = test("CarRenderer/eightHundredCarsTakeTwoDrawCalls") =
    withCarView(
        [](CarView& view)
        {
            constexpr auto carsInARow = 40;
            constexpr auto rows = 800 / carsInARow;
            auto parked = Vector<Cars> {};
            parked.resize(4);

            for (auto index = 0; index < 800; ++index)
            {
                auto car = carHeading({0.f, -1.f},
                                      (VehicleShell) (index % numVehicleShells));
                car.position = {(float) (index % carsInARow - carsInARow / 2) * 3.f,
                                (float) (index / carsInARow - rows / 2) * 8.f};

                if (index < 400)
                    view.moving.add(lit(car));
                else
                    parked[index % 4].add(CarInstance::from(car, CarLamps::Off));
            }

            view.setParked(parked);
            view.imageFrom({0.f, 150.f, 150.f}, 400.f);
            const auto& drawn = view.cars.lastDrawn();

            check(drawn.movingCars == 400);
            check(drawn.parkedCars == 400);
            check(drawn.drawCalls <= 2);
        });

auto tCarParked = test("CarRenderer/parkedAndMovingCarsLookAlike") = withCarView(
    [](CarView& view)
    {
        constexpr auto eye = Vec3 {6.f, 4.f, 6.f};
        const auto other = lit(carHeading({1.f, 0.f}, VehicleShell::BoxTruck));
        const auto car = lit(carHeading({1.f, 0.f}));

        view.moving = {car};
        const auto moving = view.imageFrom(eye, 6.f);

        auto farOff = other;
        farOff.position = {0.f, 0.f, 200.f};
        view.moving = {};
        view.setParked({{farOff}, {car}});
        const auto parked = view.imageFrom(eye, 6.f);

        check(view.cars.lastDrawn().parkedTiles == 1);
        check(view.cars.parkedCarCount() == 2);

        for (auto y = 0; y < pictureSize; y += 8)
            for (auto x = 0; x < pictureSize; x += 8)
                check(eacp::Testing::isNearColor(
                    moving.at(x, y), parked.at(x, y), 0.001f));
    });

auto tCarMissing = test("CarRenderer/aMissingParkedCarIsLeftOutUntilItReturns") =
    withCarView(
        [](CarView& view)
        {
            constexpr auto eye = Vec3 {6.f, 4.f, 6.f};
            auto behindTheEye = lit(carHeadingNorth);
            behindTheEye.position = {0.f, 0.f, 200.f};
            view.setParked({{behindTheEye}, {behindTheEye, lit(carHeadingNorth)}});

            // Each buffer of the frames in flight has to follow.
            constexpr auto numFrames = 7;

            for (auto frame = 0; frame < numFrames; ++frame)
                check(!extentOfCar(view.imageFrom(eye, 6.f)).isEmpty());

            for (auto numbers: {Vector<int> {2}, Vector<int> {0, 2}})
            {
                view.cars.setMissingParkedCars(numbers);

                for (auto frame = 0; frame < numFrames; ++frame)
                    check(extentOfCar(view.imageFrom(eye, 6.f)).isEmpty());
            }

            view.cars.setMissingParkedCars(Vector<int> {0, 1});

            for (auto frame = 0; frame < numFrames; ++frame)
                check(!extentOfCar(view.imageFrom(eye, 6.f)).isEmpty());
        });

auto tCarBytes = test("CarRenderer/aParkedCarTakes28BytesInEachBuffer") =
    withCarView(
        [](CarView& view)
        {
            constexpr auto numBuffers = eacp::GPU::StreamingBuffers::framesInFlight;
            const auto withoutCars = view.cars.gpuBytes();
            view.setParked({{lit(carHeadingNorth), lit(carHeadingNorth)}});
            check(view.cars.gpuBytes() == withoutCars + 2 * 28 * numBuffers);
        });

auto tCarBodies = test("CarRenderer/onlyCarsNearTheEyeHaveTheDetailedBody") =
    withCarView(
        [](CarView& view)
        {
            const auto detailedAt = [&](float distance)
            {
                view.moving = {lit(carHeadingNorth)};
                check(!extentOfCar(view.imageFrom({distance, 0.f, 0.f}, 6.f))
                           .isEmpty());
                return view.cars.lastDrawn().detailedCars;
            };

            check(detailedAt(carDetailStart - 1.f) == 1);
            check(detailedAt(carDetailEnd - 1.f) == 1);
            check(detailedAt(carDetailEnd + 1.f) == 0);
        });

auto tCarHoles = test("CarRenderer/theChangeOfBodiesLeavesNoHoles") = withCarView(
    [](CarView& view)
    {
        constexpr auto halfway = 0.5f * (carDetailStart + carDetailEnd);
        constexpr auto doorHeight = 0.6f;
        view.moving = {lit(carHeadingNorth)};
        const auto image = view.imageFrom({halfway, 0.f, 0.f}, 6.f);
        const auto row = pictureMiddle - (int) (doorHeight * pictureSize / 6.f);
        const auto extent = extentOfCar(image);

        for (auto x = extent.left + 8; x < extent.right - 8; ++x)
            check(!isSky(image, image.at(x, row)));
    });

auto tCarSteering = test("CarRenderer/frontWheelsTurnWithTheSteering") = withCarView(
    [](CarView& view)
    {
        // Seen from above, the wheels leave the flanks when they are turned.
        const auto widthAt = [&](float steering)
        {
            auto car = carHeadingNorth;
            car.steering = steering;
            view.moving = {lit(car)};
            const auto image = view.imageFrom({0.f, 30.f, 0.f}, 9.f, north);
            constexpr auto frontAxleRow = pictureMiddle - 41;
            auto columns = 0;

            for (auto x = 0; x < pictureSize; ++x)
                for (auto row = frontAxleRow - 9; row <= frontAxleRow + 9; ++row)
                    if (!isSky(image, image.at(x, row)))
                    {
                        ++columns;
                        break;
                    }

            return columns;
        };

        const auto straight = widthAt(0.f);
        check(widthAt(0.55f) > straight);
        check(widthAt(-0.55f) > straight);
    });

auto tCarRoll = test("CarRenderer/aPositiveRollRaisesTheRightSide") = withCarView(
    [](CarView& view)
    {
        auto car = carHeading({0.f, -1.f}, VehicleShell::ParcelTruck);
        car.roll = 0.2f;
        view.moving = {lit(car)};
        const auto image = view.imageFrom({0.f, 0.f, eyeDistance}, 14.f);

        // From behind, so that the car's right is on the right.
        const auto topAt = [&](int x)
        {
            auto y = 0;

            while (y < pictureSize && isSky(image, image.at(x, y)))
                ++y;

            return y;
        };

        check(topAt(pictureMiddle) < topAt(pictureMiddle - 20));
    });

auto tCarPlayer = test("CarRenderer/thePlayersCarCanBeLeftOutOfThePicture") =
    withCarView(
        [](CarView& view)
        {
            constexpr auto eye = Vec3 {6.f, 4.f, 6.f};

            view.cars.setPlayerCar(lit(carHeadingNorth));
            check(!extentOfCar(view.imageFrom(eye, 6.f)).isEmpty());

            view.cars.setPlayerCar(lit(carHeadingNorth), CarVisibility::ShadowOnly);
            check(extentOfCar(view.imageFrom(eye, 6.f)).isEmpty());

            view.cars.setPlayerCar(std::nullopt);
            check(extentOfCar(view.imageFrom(eye, 6.f)).isEmpty());
        });

auto tCarWindows = test("CarRenderer/theSkyShowsThroughBothFrontWindows") =
    withCarView(
        [](CarView& view)
        {
            constexpr auto visible = 4.f;
            constexpr auto pixelsPerMetre = (float) pictureSize / visible;

            struct Window
            {
                VehicleShell shell;

                // Of its middle, in metres.
                float up = 0.f;
                float forward = 0.f;
            };

            const auto pixelAt = [&](float distance, const Window& window)
            {
                auto car = carHeading({0.f, -1.f}, window.shell);
                car.height = -window.up;
                view.moving = {lit(car)};
                const auto image = view.imageFrom({distance, 0.f, 0.f}, visible);
                const auto towardsTheFront = window.forward * pixelsPerMetre;
                return image.at(pictureMiddle + (int) towardsTheFront,
                                pictureMiddle);
            };

            const auto windows =
                std::array {Window {VehicleShell::Saloon, 1.15f, 0.15f},
                            Window {VehicleShell::TaxiSuv, 1.3f, 0.2f},
                            Window {VehicleShell::Van, 1.7f, 1.3f},
                            Window {VehicleShell::BoxTruck, 1.7f, 1.8f}};

            for (const auto& window: windows)
            {
                const auto changeWithTheSky = [&](float distance)
                {
                    view.sky = {0.1f, 0.2f, 0.f};
                    const auto dark = pixelAt(distance, window);
                    view.sky = {0.1f, 0.2f, 1.f};
                    return pixelAt(distance, window).b - dark.b;
                };

                check(changeWithTheSky(eyeDistance) > 0.05f);
                check(changeWithTheSky(carGlassFadeEnd) == 0.f);
            }
        });

auto tCarWindowOrder = test("CarRenderer/theOrderOfTheCarsDoesNotShowInTheirGlass") =
    withCarView(
        [](CarView& view)
        {
            const auto carBeside = [](float right, VehicleShell shell)
            {
                auto car = carHeading({0.f, -1.f}, shell);
                car.position = {right, 0.f};
                return lit(car);
            };

            const auto first = carBeside(0.f, VehicleShell::Saloon);
            const auto second = carBeside(-3.f, VehicleShell::TaxiSuv);
            constexpr auto eye = Vec3 {eyeDistance, 2.2f, 1.f};

            view.moving = {first, second};
            const auto one = view.imageFrom(eye, 4.f);
            view.moving = {second, first};
            const auto other = view.imageFrom(eye, 4.f);

            for (auto y = 0; y < pictureSize; y += 4)
                for (auto x = 0; x < pictureSize; x += 4)
                    check(eacp::Testing::isNearColor(
                        one.at(x, y), other.at(x, y), 0.001f));
        });

auto tCarBlack = test("CarRenderer/theShadedSideOfABlackCarIsNotBlack") =
    withCarView(
        [](CarView& view)
        {
            auto car = carHeadingNorth;
            car.kind.paint = {0x10, 0x10, 0x10};

            // The sun is in the south-west.
            for (auto distance: {eyeDistance, 100.f})
            {
                view.moving = {lit(car)};
                const auto image = view.imageFrom({distance, 0.8f, 0.f}, 4.f);
                const auto doorRow = pictureMiddle - pictureSize / 7;
                const auto door = image.at(pictureMiddle - 20, doorRow);
                check(door.r + door.g + door.b > 0.1f);
            }
        });
} // namespace CarRendererTests
