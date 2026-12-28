#include "VehicleKind.h"

#include <array>

namespace blendiny::Traffic
{
namespace
{
constexpr auto sizesByShell = std::array<VehicleSize, numVehicleShells> {{
    {4.89f, 1.91f, 1.78f, 0.362f},
    {4.79f, 1.84f, 1.47f, 0.331f},
    {4.18f, 1.76f, 1.49f, 0.303f},
    {4.69f, 1.84f, 1.55f, 0.331f},
    {4.66f, 1.86f, 1.69f, 0.362f},
    {5.72f, 1.997f, 2.46f, 0.391f},
    {7.31f, 2.14f, 3.33f, 0.391f},
    {4.87f, 1.88f, 1.44f, 0.331f},
    {4.56f, 1.86f, 1.626f, 0.362f},
    {4.72f, 1.88f, 1.479f, 0.331f},
    {4.90f, 1.925f, 1.797f, 0.362f},
    {4.728f, 1.882f, 1.614f, 0.362f},
    {7.31f, 2.14f, 3.16f, 0.391f},
    {7.31f, 2.14f, 3.33f, 0.391f},
    {7.31f, 2.14f, 2.819f, 0.391f},
    {4.79f, 1.84f, 1.47f, 0.331f},
}};
} // namespace

VehicleSize sizeOf(VehicleShell shell)
{
    return sizesByShell[(std::size_t) shell];
}

double massOf(const VehicleKind& kind)
{
    constexpr auto highestLightCar = 1.65f;

    switch (kind.model)
    {
        case VehicleModel::Truck:
            return 4800.0;
        case VehicleModel::Van:
            return 2890.0;
        default:
            return sizeOf(kind.shell).height > highestLightCar ? 1920.0 : 1490.0;
    }
}
} // namespace blendiny::Traffic
