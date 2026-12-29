#pragma once

#include "Mesh.h"

#include <blendiny/Traffic/VehicleKind.h>

#include <cstdint>
#include <span>

namespace blendiny::Render
{
// What colours a vertex. Read by CarShader.
enum class CarPart : std::uint32_t
{
    Trim,
    Paint,
    Glass,
    HeadLamp,
    TailLamp,
    LeftIndicator,
    RightIndicator,
    TaxiSign,
    Wheel,

    // Also turns with the steering.
    SteeredWheel,

    // Of a door mirror. Dark glass that nothing shows through.
    Mirror,

    // The side of a window that faces the cabin.
    GlassFromInside
};

// In the car's own space: metres, plus x to its right, minus z to its front and
// the road at y 0.
struct CarVertex
{
    Vec3 position;

    // Octahedral: packedNormal().
    eacp::GPU::SNorm16x2 normal;

    // sRGB. CarPart::Paint takes the car's own colour instead. Alpha is the tint of
    // detailed windows, as in CarGlass.h, and else unused.
    eacp::GPU::UNorm8x4 colour;

    CarPart part = CarPart::Trim;

    // The middle of the wheel that a wheel's vertices turn around. Of detailed
    // windows, x and y are CarGlassPoint::onPane instead.
    Vec3 axle;
};

static_assert(sizeof(CarVertex) == 36);

// Metres behind the vehicle's middle, so the front one is negative.
struct CarAxles
{
    float frontZ = 0.f;
    float rearZ = 0.f;
};

CarAxles axlesOf(Traffic::VehicleShell shell);

// A plain body for each VehicleShell, for cars far from the viewer. All share
// `indices`, so that a single draw can mix them.
struct CarShapes
{
    std::span<const CarVertex> verticesOf(Traffic::VehicleShell shell) const;

    // Those of shell n start at n * verticesPerShell.
    eacp::Vector<CarVertex> vertices;
    int verticesPerShell = 0;

    // Within one shell, counter-clockwise seen from outside.
    eacp::Vector<std::uint32_t> indices;
};

// Touches no GPU.
CarShapes makeCarShapes();
} // namespace blendiny::Render
