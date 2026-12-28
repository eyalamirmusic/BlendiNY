// Ported from Manhattan's city/traffic.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "ParkedLooks.h"

#include <array>
#include <bitset>
#include <cmath>
#include <span>

namespace blendiny::City
{
using Traffic::VehicleModel;
using Traffic::VehiclePaint;
using Traffic::VehicleShell;

namespace
{
enum class PaintTone
{
    Black,
    Dark,
    Medium,
    Light,
    Red
};

constexpr auto numPaintTones = 5;

using ShellSet = std::bitset<Traffic::numVehicleShells>;
using ToneSet = std::bitset<numPaintTones>;

constexpr auto alternativePaints = std::array {Traffic::paintFromHex(0xe6e5df),
                                               Traffic::paintFromHex(0xaeb3b5),
                                               Traffic::paintFromHex(0x1b2129),
                                               Traffic::paintFromHex(0x4b5257),
                                               Traffic::paintFromHex(0xeeeee9),
                                               Traffic::paintFromHex(0x283741),
                                               Traffic::paintFromHex(0x9b9892),
                                               Traffic::paintFromHex(0x5e1c21),
                                               Traffic::paintFromHex(0x16364d),
                                               Traffic::paintFromHex(0x303b35),
                                               Traffic::paintFromHex(0xb9aa99),
                                               Traffic::paintFromHex(0x202124)};

double linearLight(std::uint8_t channel)
{
    auto encoded = channel / 255.0;

    return encoded < 0.04045 ? encoded / 12.92
                             : std::pow((encoded + 0.055) / 1.055, 2.4);
}

PaintTone toneOf(const VehiclePaint& paint)
{
    auto red = linearLight(paint.red);
    auto green = linearLight(paint.green);
    auto blue = linearLight(paint.blue);

    if (red > 2.6 * green && red > 2.0 * blue)
        return PaintTone::Red;

    auto brightness = red * 0.28 + green * 0.64 + blue * 0.08;

    if (brightness < 0.064)
        return PaintTone::Black;

    if (brightness > 0.655)
        return PaintTone::Light;

    return brightness > 0.277 ? PaintTone::Medium : PaintTone::Dark;
}

bool looksDark(PaintTone tone)
{
    return tone == PaintTone::Black || tone == PaintTone::Dark
           || tone == PaintTone::Red;
}

bool canBeRestyled(VehicleModel model)
{
    return model != VehicleModel::Taxi && model != VehicleModel::Van
           && model != VehicleModel::Truck;
}

// Bodies that fit on the model's wheels.
std::span<const VehicleShell> alternativeShells(VehicleModel model)
{
    using enum VehicleShell;

    static constexpr auto ofLargeSuv = std::array {TaxiSuv, PeopleCarrier, LargeSuv};
    static constexpr auto ofSaloon =
        std::array {HybridSaloon, Saloon, SportsSaloon, ElectricSaloon};
    static constexpr auto ofEstate = std::array {Saloon, HybridSaloon, Estate};
    static constexpr auto ofSportsSaloon =
        std::array {ElectricSaloon, Saloon, SportsSaloon};
    static constexpr auto ofCompactSuv =
        std::array {ElectricCrossover, TaxiSuv, CompactSuv};
    static constexpr auto ofElectricSaloon =
        std::array {SportsSaloon, Saloon, ElectricSaloon};

    switch (model)
    {
        case VehicleModel::LargeSuv:
            return ofLargeSuv;
        case VehicleModel::Saloon:
            return ofSaloon;
        case VehicleModel::Estate:
            return ofEstate;
        case VehicleModel::SportsSaloon:
            return ofSportsSaloon;
        case VehicleModel::CompactSuv:
            return ofCompactSuv;
        case VehicleModel::ElectricSaloon:
            return ofElectricSaloon;
        default:
            return {};
    }
}

VehicleShell ownShell(const Traffic::VehicleKind& kind, int choice)
{
    if (kind.model == VehicleModel::LargeSuv && kind.shell == VehicleShell::LargeSuv
        && choice % 11 < 2)
        return VehicleShell::TaxiSuv;

    if (kind.model == VehicleModel::CompactSuv && choice % 13 < 3)
        return VehicleShell::ElectricCrossover;

    return kind.shell;
}

VehicleShell shellUnlike(const ShellSet& taken,
                         VehicleShell own,
                         VehicleModel model,
                         int choice)
{
    if (!taken.test((std::size_t) own))
        return own;

    auto shells = alternativeShells(model);

    for (auto index = std::size_t {0}; index < shells.size(); ++index)
    {
        auto shell = shells[((std::size_t) choice + index) % shells.size()];

        if (!taken.test((std::size_t) shell))
            return shell;
    }

    return own;
}

VehiclePaint paintUnlike(const ToneSet& taken, const VehiclePaint& own, int choice)
{
    constexpr auto stride = std::size_t {5};

    for (auto index = std::size_t {0}; index < alternativePaints.size(); ++index)
    {
        auto& paint = alternativePaints[((std::size_t) choice + stride * index)
                                        % alternativePaints.size()];

        if (!taken.test((std::size_t) toneOf(paint)))
            return paint;
    }

    return own;
}

int choiceOf(const CarToPark& car)
{
    return (int) std::floor(car.drawn.spin * 491.57);
}

double squaredDistance(const CarToPark& car, const CarToPark& other)
{
    auto x = (double) other.position.x - car.position.x;
    auto z = (double) other.position.z - car.position.z;
    return x * x + z * z;
}

bool areInOneRow(const CarToPark& car, const CarToPark& other)
{
    constexpr auto farthest = 13.0;
    constexpr auto farthestAside = 1.4;
    constexpr auto leastAlignment = 0.96;

    auto x = (double) other.position.x - car.position.x;
    auto z = (double) other.position.z - car.position.z;
    auto aside = car.forward.x * z - car.forward.z * x;
    auto alignment = (double) car.forward.x * other.forward.x
                     + (double) car.forward.z * other.forward.z;

    return squaredDistance(car, other) <= farthest * farthest
           && std::abs(aside) <= farthestAside
           && std::abs(alignment) >= leastAlignment;
}
} // namespace

struct ParkedLooks::Surroundings
{
    ShellSet shells;
    ToneSet tones;
    bool hasLookalike = false;
};

ParkedLooks::Surroundings ParkedLooks::surroundingsOf(const CarToPark& car) const
{
    constexpr auto nextInRow = 8.4;

    auto& kind = car.drawn.kind;
    auto ownTone = toneOf(kind.paint);
    auto isHatchback = kind.model == VehicleModel::Hatchback;
    auto minds = choiceOf(car) % 4 != 0;
    auto around = Surroundings {};

    for (auto& [other, look]: neighbours)
    {
        if (!areInOneRow(car, other))
            continue;

        auto otherModel = other.drawn.kind.model;
        auto tone = toneOf(look.paint);
        around.shells.set((std::size_t) look.shell);
        around.tones.set((std::size_t) tone);

        // A hatchback has a single body, so that only its paint can differ.
        if (isHatchback && otherModel == VehicleModel::Hatchback && looksDark(tone))
        {
            for (auto dark: {PaintTone::Black, PaintTone::Dark, PaintTone::Red})
                around.tones.set((std::size_t) dark);

            around.hasLookalike |= looksDark(ownTone);
        }

        if (tone != ownTone)
            continue;

        auto isNext = squaredDistance(car, other) < nextInRow * nextInRow;
        around.hasLookalike |= look.shell == kind.shell || otherModel == kind.model
                               || (isNext && minds);
    }

    return around;
}

ParkedLook ParkedLooks::add(const CarToPark& car)
{
    auto& kind = car.drawn.kind;
    auto look = ParkedLook {kind.shell, kind.paint};

    if (!canBeRestyled(kind.model))
        return look;

    auto choice = choiceOf(car);
    auto around = surroundingsOf(car);
    look.shell =
        shellUnlike(around.shells, ownShell(kind, choice), kind.model, choice);

    if (around.hasLookalike)
        look.paint = paintUnlike(around.tones, kind.paint, choice);

    neighbours.add({car, look});
    return look;
}

void ParkedLooks::completeDeliveries()
{
    neighbours.eraseIf([](const Neighbour& neighbour)
                       { return neighbour.car.makesWayForDelivery; });
}
} // namespace blendiny::City
