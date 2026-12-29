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

constexpr auto cornersOfATriangle = 3;

void moveGlassToTheEnd(CarDetailShapes& shapes,
                       CarDetailShapes::IndexRun& run,
                       const eacp::Vector<CarVertex>& body)
{
    auto glass = eacp::Vector<std::uint32_t> {};
    auto end = run.first;

    for (auto corner = run.first; corner < run.first + run.count;
         corner += cornersOfATriangle)
    {
        const auto isGlass =
            body[(int) shapes.indices[corner]].part == CarPart::Glass;

        for (auto next = corner; next < corner + cornersOfATriangle; ++next)
        {
            const auto index = shapes.indices[next];

            if (isGlass)
                glass.add(index);
            else
                shapes.indices[end++] = index;
        }
    }

    run.opaqueCount = end - run.first;
    std::ranges::copy(glass, shapes.indices.begin() + end);
}

CarVertex seenFromInside(CarVertex vertex)
{
    vertex.normal = packedNormal(-unpackedNormal(vertex.normal));
    vertex.part = CarPart::GlassFromInside;
    return vertex;
}

eacp::Vector<CarVertex> glassTriangles(const eacp::Vector<CarVertex>& body,
                                       std::span<const std::uint32_t> glassIndices)
{
    auto triangles = eacp::Vector<CarVertex> {};

    for (auto corner = std::size_t {0}; corner < glassIndices.size();
         corner += cornersOfATriangle)
        for (auto turned: {0, 2, 1})
            triangles.add(seenFromInside(
                body[(int) glassIndices[corner + (std::size_t) turned]]));

    for (auto index: glassIndices)
        triangles.add(body[(int) index]);

    return triangles;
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

std::span<const CarVertex> CarDetailShapes::glassVerticesOf(VehicleShell shell) const
{
    return std::span {glassVertices.data(), (std::size_t) glassVertices.size()}
        .subspan((std::size_t) ((int) shell * glassVerticesPerShell),
                 (std::size_t) glassVerticesPerShell);
}

std::span<const std::uint32_t> CarDetailShapes::indicesOf(CarForm form) const
{
    const auto& run = indexRuns[(int) form];

    return std::span {indices.data(), (std::size_t) indices.size()}.subspan(
        (std::size_t) run.first, (std::size_t) run.count);
}

std::span<const std::uint32_t> CarDetailShapes::opaqueIndicesOf(CarForm form) const
{
    return indicesOf(form).first((std::size_t) indexRuns[(int) form].opaqueCount);
}

CarDetailShapes makeCarDetailShapes()
{
    auto shapes = CarDetailShapes {};
    auto bodies = std::array<eacp::Vector<CarVertex>, Traffic::numVehicleShells> {};
    auto glass = bodies;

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
        surfaces.setRearGlassTint(rearCarGlassTintOf((VehicleShell) shell));
        addBody(surfaces, (VehicleShell) shell);

        if (isFirstOfItsForm)
        {
            run.count = shapes.indices.size() - run.first;
            moveGlassToTheEnd(shapes, run, body);
        }

        const auto form = formOf((VehicleShell) shell);
        const auto glassIndices =
            shapes.indicesOf(form).subspan((std::size_t) run.opaqueCount);
        glass[(std::size_t) shell] = glassTriangles(body, glassIndices);

        shapes.verticesPerShell = std::max(shapes.verticesPerShell, body.size());
        shapes.glassVerticesPerShell = std::max(shapes.glassVerticesPerShell,
                                                glass[(std::size_t) shell].size());
    }

    for (auto& body: bodies)
    {
        body.resize(shapes.verticesPerShell);
        shapes.vertices.addFrom(body);
    }

    for (auto& triangles: glass)
    {
        triangles.resize(shapes.glassVerticesPerShell);
        shapes.glassVertices.addFrom(triangles);
    }

    return shapes;
}
} // namespace blendiny::Render
