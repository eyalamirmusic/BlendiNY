#include <blendiny/Render/CarShapes.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>

using namespace nano;

namespace CarShapesTests
{
using namespace blendiny::Render;
using blendiny::Traffic::numVehicleShells;
using blendiny::Traffic::sizeOf;
using blendiny::Traffic::VehicleShell;

namespace
{
bool isClose(float a, float b, float tolerance)
{
    return std::abs(a - b) <= tolerance;
}

void forEachShell(void (*body)(const CarShapes& shapes, VehicleShell shell))
{
    const auto shapes = makeCarShapes();

    for (auto shell = 0; shell < numVehicleShells; ++shell)
        body(shapes, (VehicleShell) shell);
}
} // namespace

auto tCarShapeSize = test("CarShapes/eachShellFillsItsSize") = []
{
    forEachShell(
        [](const CarShapes& shapes, VehicleShell shell)
        {
            constexpr auto lampsAndWheels = 0.03f;
            const auto size = sizeOf(shell);
            auto bounds = Bounds {};

            for (const auto& vertex: shapes.verticesOf(shell))
                if (vertex.part != CarPart::TaxiSign)
                    bounds.include(vertex.position);

            check(isClose(bounds.maximum.y, size.height, 0.001f));

            check(isClose(bounds.maximum.x - bounds.minimum.x,
                          size.width,
                          2 * lampsAndWheels));
            check(isClose(bounds.maximum.z - bounds.minimum.z,
                          size.length,
                          2 * lampsAndWheels));
            check(isClose(bounds.maximum.x, -bounds.minimum.x, 0.001f));
        });
};

auto tCarShapeWheels =
    test("CarShapes/fourWheelsTouchTheGroundAndNothingElseDoes") = []
{
    forEachShell(
        [](const CarShapes& shapes, VehicleShell shell)
        {
            constexpr auto quarters = 4;
            const auto radius = sizeOf(shell).wheelRadius;
            auto lowestWheel = std::array<float, quarters> {1.f, 1.f, 1.f, 1.f};
            auto lowestOther = 1.f;

            for (const auto& vertex: shapes.verticesOf(shell))
            {
                const auto& [x, y, z] = vertex.position;
                const auto isOfSharedOrigin = x == 0.f && y == 0.f && z == 0.f;

                if (vertex.part == CarPart::Wheel)
                {
                    const auto quarter = (x > 0.f ? 1 : 0) + (z > 0.f ? 2 : 0);
                    auto& lowest = lowestWheel[(std::size_t) quarter];
                    lowest = std::min(lowest, y);

                    check(vertex.axle.y == radius);
                    check(std::hypot(y - radius, z - vertex.axle.z)
                          < radius + 0.001f);
                }
                else if (!isOfSharedOrigin)
                {
                    lowestOther = std::min(lowestOther, y);
                }
            }

            for (auto lowest: lowestWheel)
                check(isClose(lowest, 0.f, 0.001f));

            check(lowestOther > 0.08f);
        });
};

auto tCarShapeWinding = test("CarShapes/trianglesFaceTheWayTheirNormalsDo") = []
{
    forEachShell(
        [](const CarShapes& shapes, VehicleShell shell)
        {
            const auto vertices = shapes.verticesOf(shell);
            auto numVisible = 0;

            for (auto first = 0; first < shapes.indices.size(); first += 3)
            {
                const auto& a = vertices[shapes.indices[first]];
                const auto& b = vertices[shapes.indices[first + 1]];
                const auto& c = vertices[shapes.indices[first + 2]];
                const auto facing =
                    cross(b.position - a.position, c.position - a.position);

                if (length(facing) < 1e-6f)
                    continue;

                ++numVisible;
                check(dot(facing, unpackedNormal(a.normal)) > 0.f);
            }

            check(numVisible > 250);
        });
};

auto tCarShapeOutwards = test("CarShapes/bodiesFaceOutwards") = []
{
    forEachShell(
        [](const CarShapes& shapes, VehicleShell shell)
        {
            constexpr auto mostly = 0.7f;
            const auto endsFrom = 0.48f * sizeOf(shell).length;

            for (const auto& vertex: shapes.verticesOf(shell))
            {
                const auto normal = unpackedNormal(vertex.normal);
                const auto& position = vertex.position;

                if (vertex.part == CarPart::Wheel || length(position) == 0.f)
                    continue;

                check(normal.y > -0.5f);

                if (std::abs(normal.x) > mostly)
                    check(normal.x * position.x > 0.f);

                if (std::abs(normal.z) > mostly && std::abs(position.z) > endsFrom)
                    check(normal.z * position.z > 0.f);
            }
        });
};

auto tCarShapeWindows =
    test("CarShapes/everyShellHasAWindscreenAheadOfItsMiddle") = []
{
    forEachShell(
        [](const CarShapes& shapes, VehicleShell shell)
        {
            const auto vertices = shapes.verticesOf(shell);

            check(std::ranges::any_of(vertices,
                                      [](const CarVertex& vertex)
                                      {
                                          const auto normal =
                                              unpackedNormal(vertex.normal);
                                          return vertex.part == CarPart::Glass
                                                 && normal.z < -0.3f
                                                 && vertex.position.z < 0.f;
                                      }));
        });
};
} // namespace CarShapesTests
