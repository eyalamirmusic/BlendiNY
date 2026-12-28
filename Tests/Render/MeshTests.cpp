#include "Common.h"

using namespace nano;

namespace MeshTests
{
using namespace RenderTests;
using namespace blendiny::Render;

auto tVerticesArePacked =
    test("Mesh/verticesArePacked") = [] { check(sizeof(MeshVertex) == 20); };

auto tBoundsFollowVertices = test("Mesh/boundsHoldEveryVertex") = []
{
    check(Mesh {}.bounds.empty());

    const auto mesh = boxAt({10.f, 20.f, -30.f}, 2.f, Color::red());

    check(mesh.bounds.minimum == Vec3 {8.f, 18.f, -32.f});
    check(mesh.bounds.maximum == Vec3 {12.f, 22.f, -28.f});
};

auto tColourBytes = test("Mesh/coloursAreKeptAsSrgbBytes") = []
{
    auto mesh = Mesh {};
    mesh.addVertex({}, {0.f, 1.f, 0.f}, Color::fromRGB(0x4080c0));

    const auto& colour = mesh.vertices[0].colour;

    check(colour.values[0] == 0x40);
    check(colour.values[1] == 0x80);
    check(colour.values[2] == 0xc0);
};

auto tNormals = test("Mesh/normalsSurvivePackingInEveryDirection") = []
{
    for (auto x = -2; x <= 2; ++x)
        for (auto y = -2; y <= 2; ++y)
            for (auto z = -2; z <= 2; ++z)
            {
                if (x == 0 && y == 0 && z == 0)
                    continue;

                const auto normal =
                    normalize(Vec3 {(float) x, (float) y, (float) z});
                const auto unpacked = unpackedNormal(packedNormal(normal));

                check(length(unpacked - normal) < 0.0002f);
            }
};
} // namespace MeshTests
