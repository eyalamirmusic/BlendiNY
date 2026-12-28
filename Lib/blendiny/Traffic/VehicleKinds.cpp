#include "VehicleKinds.h"

#include <array>
#include <cmath>
#include <string_view>

namespace blendiny::Traffic
{
namespace
{
template <typename... Hex>
constexpr std::array<VehiclePaint, sizeof...(Hex)> paintsFromHex(Hex... hex)
{
    return {paintFromHex((std::uint32_t) hex)...};
}

constexpr auto privatePaints = paintsFromHex(0x11161b,
                                             0x343638,
                                             0xc8c8c7,
                                             0xdedbd5,
                                             0x26373f,
                                             0x13181f,
                                             0x14191c,
                                             0x28364b,
                                             0xe9e9e5,
                                             0x9d9fa2,
                                             0x414950,
                                             0x701814,
                                             0xe5e4df,
                                             0x7d837b,
                                             0x1b1b1d,
                                             0xd5d8db,
                                             0x244038,
                                             0x81332c,
                                             0xf1efea,
                                             0x132945,
                                             0x958578,
                                             0x151618,
                                             0xbec5c8,
                                             0x434548);

constexpr auto electricPaints = paintsFromHex(
    0x151719, 0xd8dce2, 0xf1f2ef, 0x252e3a, 0x0c2956, 0x6a1021, 0x545860);

constexpr auto hireCarPaints = paintsFromHex(0x090d11, 0x1c2228, 0x141519);

constexpr auto taxiPaints =
    paintsFromHex(0xffad01, 0xffb814, 0xffb000, 0xfeb409, 0xffae05);

constexpr auto greenTaxiPaint = paintFromHex(0x86bc37);

constexpr auto schoolBusPaints = paintsFromHex(0xffa304, 0xfaa908, 0xffb113);

constexpr auto loadingParcelTruckPaints =
    paintsFromHex(0x402d24, 0x26354c, 0xe9e6d9, 0xe2e4dd);

constexpr auto loadingVehiclePaints = paintsFromHex(
    0xe7e7e3, 0xe5e4de, 0xcccdc7, 0xeeeae1, 0xe4e3d8, 0xbabbbf, 0xf3f2ed, 0xeeeae9);

constexpr auto numBodyVariants = 19;
constexpr auto firstSchoolBusVariant = 16;

struct Draws
{
    int bodyVariant() const { return (int) (spin * 113.71) % numBodyVariants; }

    VehicleModel model = VehicleModel::Saloon;
    double sample = 0.0;

    // Radians.
    double spin = 0.0;
};

// One digit for each equally likely model.
constexpr std::string_view modelCodesOf(VehicleMix mix)
{
    switch (mix)
    {
        case VehicleMix::Busy:
            return "010741459834627410";
        case VehicleMix::Local:
            return "1003248518079015";
        case VehicleMix::Passing:
            return "41940817423891";
        case VehicleMix::Parked:
            return "01023178091280";
    }

    return "1";
}

VehicleModel drawModel(LaneRandom& random, VehicleMix mix)
{
    auto codes = modelCodesOf(mix);
    auto index = (std::size_t) (random.next() * (double) codes.size());
    return (VehicleModel) (codes[index] - '0');
}

void skipLicencePlate(LaneRandom& random)
{
    random.next();
}

Draws drawFor(LaneRandom& random, VehicleMix mix)
{
    auto draws = Draws {.model = drawModel(random, mix)};

    if (draws.model != VehicleModel::Taxi)
        draws.sample = random.next();

    skipLicencePlate(random);
    draws.spin = random.next() * 6.283;

    return draws;
}

VehicleShell taxiShell(int variant)
{
    if (variant < 5)
        return VehicleShell::PeopleCarrier;

    if (variant < 7)
        return VehicleShell::ElectricCrossover;

    return variant < 13 ? VehicleShell::TaxiSuv : VehicleShell::HybridSaloon;
}

VehicleShell truckShell(int variant)
{
    if (variant < 10)
        return VehicleShell::ParcelTruck;

    return variant < firstSchoolBusVariant ? VehicleShell::BoxTruck
                                           : VehicleShell::SchoolBus;
}

VehicleShell shellOf(const Draws& draws)
{
    if (draws.model == VehicleModel::Taxi)
        return taxiShell(draws.bodyVariant());

    if (draws.model == VehicleModel::Truck)
        return truckShell(draws.bodyVariant());

    return privateShell(draws.model, draws.spin);
}

double hireCarShare(VehicleModel model, VehicleMix mix)
{
    if (mix == VehicleMix::Parked)
        return 0.0;

    auto isLocal = mix == VehicleMix::Local;

    switch (model)
    {
        case VehicleModel::LargeSuv:
        case VehicleModel::Saloon:
        case VehicleModel::CompactSuv:
            return isLocal ? 0.107 : 0.229;
        default:
            return 0.0;
    }
}

bool isGreenTaxi(const Draws& draws, World::PointXZ position)
{
    auto isUptown = position.z + 0.063 * position.x < -9550.0;
    return isUptown && draws.spin < 1.18;
}

VehiclePaint taxiPaint(const Draws& draws, World::PointXZ position)
{
    if (isGreenTaxi(draws, position))
        return greenTaxiPaint;

    return taxiPaints[(std::size_t) (draws.spin * 91.51) % taxiPaints.size()];
}

VehiclePaint parcelTruckPaint(int variant)
{
    if (variant < 4)
        return paintFromHex(0x412f25);

    if (variant < 6)
        return paintFromHex(0x203346);

    return paintFromHex(variant < 9 ? 0xe9e7e1 : 0xc7cac9);
}

VehiclePaint deliveryPaint(double sample)
{
    if (sample < 0.09)
        return paintFromHex(0x203246);

    if (sample < 0.24)
        return paintFromHex(0xa6aaa8);

    return paintFromHex(sample < 0.37 ? 0xd6d1bf : 0xe7e7e3);
}

VehiclePaint truckPaint(const Draws& draws)
{
    auto variant = draws.bodyVariant();

    switch (truckShell(variant))
    {
        case VehicleShell::ParcelTruck:
            return parcelTruckPaint(variant);
        case VehicleShell::SchoolBus:
            return schoolBusPaints[(std::size_t) (variant - firstSchoolBusVariant)];
        default:
            return deliveryPaint(draws.sample);
    }
}

VehiclePaint carPaint(const Draws& draws, VehicleMix mix)
{
    auto sample = draws.sample;

    if (draws.model == VehicleModel::ElectricSaloon)
        return electricPaints[(std::size_t) (sample * 211.0)
                              % electricPaints.size()];

    if (sample < hireCarShare(draws.model, mix))
        return hireCarPaints[(std::size_t) (sample * 98.0) % hireCarPaints.size()];

    return privatePaints[(std::size_t) (sample * (double) privatePaints.size())];
}

VehiclePaint paintOf(const Draws& draws, VehicleMix mix, World::PointXZ position)
{
    switch (draws.model)
    {
        case VehicleModel::Taxi:
            return taxiPaint(draws, position);
        case VehicleModel::Van:
            return deliveryPaint(draws.sample);
        case VehicleModel::Truck:
            return truckPaint(draws);
        default:
            return carPaint(draws, mix);
    }
}
} // namespace

VehicleKind
    drawVehicleKind(LaneRandom& random, VehicleMix mix, World::PointXZ position)
{
    return drawVehicle(random, mix, position).kind;
}

VehicleDraw drawVehicle(LaneRandom& random, VehicleMix mix, World::PointXZ position)
{
    auto draws = drawFor(random, mix);

    return {.kind = {.model = draws.model,
                     .shell = shellOf(draws),
                     .paint = paintOf(draws, mix, position)},
            .spin = draws.spin};
}

VehicleShell privateShell(VehicleModel model, double spin)
{
    auto seed = spin * 17.318;
    auto fraction = seed - std::floor(seed);

    if (model == VehicleModel::LargeSuv && fraction < 0.246)
        return VehicleShell::PeopleCarrier;

    if (model == VehicleModel::Saloon && fraction < 0.384)
        return VehicleShell::HybridSaloon;

    return (VehicleShell) model;
}

VehicleKind drawDeliveryKind(LaneRandom& random, VehicleShell shell)
{
    auto draws = drawFor(random, VehicleMix::Parked);
    auto seed = (std::size_t) (draws.spin * 223.4);
    auto paint =
        shell == VehicleShell::ParcelTruck
            ? loadingParcelTruckPaints[seed % loadingParcelTruckPaints.size()]
            : loadingVehiclePaints[seed % loadingVehiclePaints.size()];

    return {.model =
                shell == VehicleShell::Van ? VehicleModel::Van : VehicleModel::Truck,
            .shell = shell,
            .paint = paint};
}
} // namespace blendiny::Traffic
