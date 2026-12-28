#pragma once

#include <cstdint>

namespace blendiny::Traffic
{
// How a vehicle behaves. The values are Blendi's codes.
enum class VehicleModel
{
    LargeSuv = 0,
    Saloon = 1,
    Hatchback = 2,
    Estate = 3,
    Taxi = 4,
    Van = 5,
    Truck = 6,
    SportsSaloon = 7,
    CompactSuv = 8,
    ElectricSaloon = 9
};

// The body it has. The values are Blendi's codes.
enum class VehicleShell
{
    LargeSuv = 0,
    Saloon = 1,
    Hatchback = 2,
    Estate = 3,
    TaxiSuv = 4,
    Van = 5,
    BoxTruck = 6,
    SportsSaloon = 7,
    CompactSuv = 8,
    ElectricSaloon = 9,
    PeopleCarrier = 10,
    ElectricCrossover = 11,
    ParcelTruck = 12,
    LoadingTruck = 13,
    SchoolBus = 14,
    HybridSaloon = 15
};

constexpr auto numVehicleShells = 16;

// Metres.
struct VehicleSize
{
    float length = 0.f;
    float width = 0.f;
    float height = 0.f;
    float wheelRadius = 0.f;
};

VehicleSize sizeOf(VehicleShell shell);

// sRGB-encoded.
struct VehiclePaint
{
    bool operator==(const VehiclePaint&) const = default;

    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;
};

// From 0xRRGGBB.
constexpr VehiclePaint paintFromHex(std::uint32_t hex)
{
    return {.red = (std::uint8_t) (hex >> 16),
            .green = (std::uint8_t) (hex >> 8),
            .blue = (std::uint8_t) hex};
}

struct VehicleKind
{
    bool operator==(const VehicleKind&) const = default;

    VehicleModel model = VehicleModel::Saloon;
    VehicleShell shell = VehicleShell::Saloon;
    VehiclePaint paint;
};

// Kilograms.
double massOf(const VehicleKind& kind);
} // namespace blendiny::Traffic
