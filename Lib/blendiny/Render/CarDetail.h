#pragma once

#include "CarShapes.h"

namespace blendiny::Render
{
// The kinds of body near the viewer. Shells of one form have the same pieces, each
// at its own size and place.
enum class CarForm
{
    // Two windows on each side: hatchbacks and electric cars too.
    Saloon,

    // Three windows on each side: estates and people carriers too.
    Suv,
    Van,
    BoxTruck,
    ParcelTruck,
    SchoolBus
};

constexpr auto numCarForms = 6;

CarForm formOf(Traffic::VehicleShell shell);

// The bodies of cars near the viewer. Touches no GPU.
struct CarDetailShapes
{
    struct IndexRun
    {
        int first = 0;
        int count = 0;

        // The windows come after these.
        int opaqueCount = 0;
    };

    std::span<const CarVertex> verticesOf(Traffic::VehicleShell shell) const;
    std::span<const CarVertex> glassVerticesOf(Traffic::VehicleShell shell) const;
    std::span<const std::uint32_t> indicesOf(CarForm form) const;
    std::span<const std::uint32_t> opaqueIndicesOf(CarForm form) const;

    // As in CarShapes. What a shell does not need of its share is unused.
    eacp::Vector<CarVertex> vertices;
    int verticesPerShell = 0;

    // Within one shell, counter-clockwise seen from outside.
    eacp::Vector<std::uint32_t> indices;

    // By CarForm.
    eacp::Array<IndexRun, numCarForms> indexRuns {};

    // The windows once more, as triangles without indices, so that a single draw can
    // mix all shells. Each is there from inside and then, after all of those, from
    // outside. With back faces culled, that draws the far windows of a cabin before
    // the near ones. What a shell does not need of its share collapses.
    eacp::Vector<CarVertex> glassVertices;
    int glassVerticesPerShell = 0;
};

CarDetailShapes makeCarDetailShapes();
} // namespace blendiny::Render
