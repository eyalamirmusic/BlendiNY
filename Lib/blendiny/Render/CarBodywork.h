#pragma once

#include "CarSurfaces.h"

namespace blendiny::Render
{
namespace CarFinishes
{
constexpr auto paint = CarFinish {};
constexpr auto glass = CarFinish {CarPart::Glass, 0x364754u};
constexpr auto mirror = CarFinish {CarPart::Mirror, 0x364754u};
constexpr auto lining = carTrim(0x343434u);
constexpr auto headLamp = CarFinish {CarPart::HeadLamp, 0xced9ddu};
constexpr auto tailLamp = CarFinish {CarPart::TailLamp, 0x8a1512u};
constexpr auto taxiSign = CarFinish {CarPart::TaxiSign, 0xf5f1e1u};
constexpr auto hollow = carTrim(0x0a0b0bu);
constexpr auto black = carTrim(0x212326u);
constexpr auto lampHousing = carTrim(0x455665u);
constexpr auto chrome = carTrim(0xbabfbfu);
constexpr auto steel = carTrim(0xacaeacu);
constexpr auto numberPlate = carTrim(0xb8babbu);
constexpr auto openDoor = carTrim(0x0e0f10u);

// `side` is -1 on the left and 1 on the right.
constexpr CarFinish indicatorOn(float side)
{
    return {side < 0.f ? CarPart::LeftIndicator : CarPart::RightIndicator,
            0xa8691cu};
}
} // namespace CarFinishes

// The outside of one flank: how far it is from the middle, in metres, by the
// distance forward and the height.
class CarFlank
{
public:
    using HalfWidth = std::function<float(float, float)>;

    CarFlank(CarSurfaces& surfacesToUse, HalfWidth halfWidthToUse, float sideToUse);

    // `proud` is how far out from the flank it is.
    Vec3 at(float forward, float up, float proud = 0.f) const;

    // A grid of places from at(), with the flank's own normals.
    void addGrid(const CarFinish& finish,
                 int along,
                 int across,
                 const CarSurfaces::Surface& surface) const;

    // The same places, seen from inside the vehicle.
    void addLining(int along, int across, const CarSurfaces::Surface& surface) const;

    struct WheelArch
    {
        float axle = 0.f;
        float wheelRadius = 0.f;
        float radius = 0.f;

        // Of the flank.
        float bottom = 0.f;

        // Of the flange around the opening.
        CarFinish flange;
        float flangeWidth = 0.f;
        float flangeProud = 0.02f;
    };

    // The flank above a wheel up to `top`, which takes the distance forward, with
    // the opening, its flange and the hollow behind it.
    void addWheelArch(const WheelArch& arch,
                      const std::function<float(float)>& top) const;

private:
    CarSurfaces& surfaces;
    HalfWidth halfWidth;
    float side;
};

// What is below the windows inside a cabin: its floor, the insides of its doors and
// its front and rear walls. Distances are forward of the vehicle's middle.
struct CabinWell
{
    float rear = 0.f;
    float front = 0.f;
    float floor = 0.f;
    float halfWidthAtFloor = 0.f;

    // The upper edge on both sides, by the distance forward and the side, and those
    // at the front and the rear, by the share from -1 on the left to 1 on the right.
    std::function<Vec3(float, float)> sideRim;
    std::function<Vec3(float)> frontRim;

    // Without it, there is no rear wall.
    std::function<Vec3(float)> rearRim;
};

void addCabinWell(CarSurfaces& surfaces, const CabinWell& well);

struct CarWheelPlace
{
    // Forward of the car's middle.
    float axle = 0.f;

    // Of the wheel's middle, to the right.
    float right = 0.f;
    float radius = 0.f;
    float width = 0.f;
    CarPart part = CarPart::Wheel;
};

void addCarWheel(CarSurfaces& surfaces, const CarWheelPlace& place);

// All four, at the shell's axles. The front ones steer. `inset` is how far their
// middles are inside the vehicle's sides.
void addCarWheels(CarSurfaces& surfaces, Traffic::VehicleShell shell, float inset);

void addPassengerCar(CarSurfaces& surfaces, Traffic::VehicleShell shell);
void addTruckOrVan(CarSurfaces& surfaces, Traffic::VehicleShell shell);
void addParcelTruck(CarSurfaces& surfaces, Traffic::VehicleShell shell);
} // namespace blendiny::Render
