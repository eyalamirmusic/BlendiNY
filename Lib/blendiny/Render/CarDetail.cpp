#include "CarDetail.h"

#include "CarBodywork.h"

#include <algorithm>
#include <array>

namespace blendiny::Render
{
using Traffic::VehicleShell;

namespace
{
void addBody(CarSurfaces& surfaces, VehicleShell shell)
{
    switch (formOf(shell))
    {
        case CarForm::Saloon:
        case CarForm::Suv:
            return addPassengerCar(surfaces, shell);
        case CarForm::Van:
        case CarForm::BoxTruck:
        case CarForm::SchoolBus:
            return addTruckOrVan(surfaces, shell);
        case CarForm::ParcelTruck:
            return addParcelTruck(surfaces, shell);
    }
}
} // namespace

CarForm formOf(VehicleShell shell)
{
    switch (shell)
    {
        case VehicleShell::Saloon:
        case VehicleShell::Hatchback:
        case VehicleShell::SportsSaloon:
        case VehicleShell::ElectricSaloon:
        case VehicleShell::ElectricCrossover:
        case VehicleShell::HybridSaloon:
            return CarForm::Saloon;
        case VehicleShell::LargeSuv:
        case VehicleShell::Estate:
        case VehicleShell::TaxiSuv:
        case VehicleShell::CompactSuv:
        case VehicleShell::PeopleCarrier:
            return CarForm::Suv;
        case VehicleShell::Van:
            return CarForm::Van;
        case VehicleShell::BoxTruck:
        case VehicleShell::LoadingTruck:
            return CarForm::BoxTruck;
        case VehicleShell::ParcelTruck:
            return CarForm::ParcelTruck;
        case VehicleShell::SchoolBus:
            return CarForm::SchoolBus;
    }

    return CarForm::Saloon;
}

std::span<const CarVertex> CarDetailShapes::verticesOf(VehicleShell shell) const
{
    return std::span {vertices.data(), (std::size_t) vertices.size()}.subspan(
        (std::size_t) ((int) shell * verticesPerShell),
        (std::size_t) verticesPerShell);
}

std::span<const std::uint32_t> CarDetailShapes::indicesOf(CarForm form) const
{
    const auto& run = indexRuns[(int) form];

    return std::span {indices.data(), (std::size_t) indices.size()}.subspan(
        (std::size_t) run.first, (std::size_t) run.count);
}

CarDetailShapes makeCarDetailShapes()
{
    auto shapes = CarDetailShapes {};
    auto bodies = std::array<eacp::Vector<CarVertex>, Traffic::numVehicleShells> {};

    for (auto shell = 0; shell < Traffic::numVehicleShells; ++shell)
    {
        auto& body = bodies[(std::size_t) shell];
        auto& run = shapes.indexRuns[(int) formOf((VehicleShell) shell)];
        const auto isFirstOfItsForm = run.count == 0;

        if (isFirstOfItsForm)
            run.first = shapes.indices.size();

        auto surfaces =
            CarSurfaces {body,
                         shapes.indices,
                         isFirstOfItsForm ? CarSurfaces::Indices::Added
                                          : CarSurfaces::Indices::Skipped};
        addBody(surfaces, (VehicleShell) shell);

        if (isFirstOfItsForm)
            run.count = shapes.indices.size() - run.first;

        shapes.verticesPerShell = std::max(shapes.verticesPerShell, body.size());
    }

    for (auto& body: bodies)
    {
        body.resize(shapes.verticesPerShell);
        shapes.vertices.addFrom(body);
    }

    return shapes;
}
} // namespace blendiny::Render
