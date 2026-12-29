#include <blendiny/Render/CarDetail.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>

using namespace nano;

namespace CarDetailTests
{
using namespace blendiny::Render;
using blendiny::Traffic::numVehicleShells;
using blendiny::Traffic::sizeOf;
using blendiny::Traffic::VehicleShell;

namespace
{
constexpr auto quarters = 4;

struct ShellCheck
{
    const CarDetailShapes& shapes;
    VehicleShell shell;

    // Each vertex once for every triangle that uses it.
    template <typename Visit>
    void forEachUsedVertex(Visit&& visit) const
    {
        const auto vertices = shapes.verticesOf(shell);

        for (auto index: shapes.indicesOf(formOf(shell)))
            visit(vertices[index]);
    }
};

void forEachShell(void (*body)(const ShellCheck&))
{
    const auto shapes = makeCarDetailShapes();

    for (auto shell = 0; shell < numVehicleShells; ++shell)
        body({shapes, (VehicleShell) shell});
}

bool isOfAWheel(const CarVertex& vertex)
{
    return vertex.part == CarPart::Wheel || vertex.part == CarPart::SteeredWheel;
}
} // namespace

auto tCarDetailForms = test("CarDetail/everyShellHasOneOfSixForms") = []
{
    const auto shapes = makeCarDetailShapes();
    auto shellsOfForm = std::array<int, numCarForms> {};

    for (auto shell = 0; shell < numVehicleShells; ++shell)
    {
        const auto form = formOf((VehicleShell) shell);
        ++shellsOfForm[(std::size_t) form];
        check(shapes.indicesOf(form).size() > 3000);
    }

    for (auto count: shellsOfForm)
        check(count > 0);

    check(formOf(VehicleShell::Van) == CarForm::Van);
    check(formOf(VehicleShell::TaxiSuv) == CarForm::Suv);
    check(formOf(VehicleShell::SchoolBus) == CarForm::SchoolBus);
};

auto tCarDetailBudget = test("CarDetail/noBodyHasMoreThan3800Vertices") = []
{ check(makeCarDetailShapes().verticesPerShell <= 3800); };

auto tCarDetailIndices = test("CarDetail/indicesStayWithinTheShell") = []
{
    const auto shapes = makeCarDetailShapes();

    for (auto index: shapes.indices)
        check((int) index < shapes.verticesPerShell);
};

auto tCarDetailSize = test("CarDetail/eachShellFillsItsLengthAndHeight") = []
{
    forEachShell(
        [](const ShellCheck& body)
        {
            const auto size = sizeOf(body.shell);
            auto bounds = Bounds {};

            body.forEachUsedVertex(
                [&](const CarVertex& vertex)
                {
                    if (vertex.part != CarPart::TaxiSign)
                        bounds.include(vertex.position);
                });

            const auto length = bounds.maximum.z - bounds.minimum.z;
            check(std::abs(bounds.maximum.y - size.height) < 0.03f);
            check(length > size.length - 0.1f && length < size.length + 0.25f);
            check(std::abs(bounds.minimum.y) < 0.001f);
            check(std::abs(bounds.maximum.x + bounds.minimum.x) < 0.001f);

            constexpr auto mirrors = 0.6f;
            check(bounds.maximum.x - bounds.minimum.x < size.width + mirrors);
        });
};

auto tCarDetailWheels =
    test("CarDetail/wheelsStandAtTheAxlesAndTheFrontOnesSteer") = []
{
    forEachShell(
        [](const ShellCheck& body)
        {
            const auto radius = sizeOf(body.shell).wheelRadius;
            const auto axles = axlesOf(body.shell);
            auto lowest = std::array<float, quarters> {1.f, 1.f, 1.f, 1.f};

            body.forEachUsedVertex(
                [&](const CarVertex& vertex)
                {
                    const auto& [x, y, z] = vertex.position;

                    if (!isOfAWheel(vertex))
                    {
                        check(y > 0.08f);
                        return;
                    }

                    const auto isFront = vertex.part == CarPart::SteeredWheel;
                    check(vertex.axle.z == (isFront ? axles.frontZ : axles.rearZ));
                    check(vertex.axle.y == radius);
                    check(vertex.axle.x * x > 0.f);
                    check(std::hypot(y - radius, z - vertex.axle.z)
                          < radius + 0.001f);

                    const auto quarter = (x > 0.f ? 1 : 0) + (isFront ? 0 : 2);
                    auto& low = lowest[(std::size_t) quarter];
                    low = std::min(low, y);
                });

            for (auto low: lowest)
                check(std::abs(low) < 0.001f);
        });
};

auto tCarDetailWinding = test("CarDetail/trianglesFaceTheWayTheirNormalsDo") = []
{
    forEachShell(
        [](const ShellCheck& body)
        {
            const auto vertices = body.shapes.verticesOf(body.shell);
            const auto indices = body.shapes.indicesOf(formOf(body.shell));
            auto numWrong = 0;

            for (auto first = std::size_t {0}; first < indices.size(); first += 3)
            {
                const auto& a = vertices[indices[first]];
                const auto& b = vertices[indices[first + 1]];
                const auto& c = vertices[indices[first + 2]];
                const auto facing =
                    cross(b.position - a.position, c.position - a.position);
                const auto normal = unpackedNormal(a.normal)
                                    + unpackedNormal(b.normal)
                                    + unpackedNormal(c.normal);

                if (length(facing) > 1e-6f && dot(facing, normal) <= 0.f)
                    ++numWrong;
            }

            check(numWrong == 0);
        });
};

auto tCarDetailParts = test("CarDetail/everyShellHasLampsOnBothSidesAndGlass") = []
{
    forEachShell(
        [](const ShellCheck& body)
        {
            const auto has = [&](CarPart part, float right, float back)
            {
                auto found = false;

                body.forEachUsedVertex(
                    [&](const CarVertex& vertex)
                    {
                        found = found
                                || (vertex.part == part
                                    && vertex.position.x * right > 0.f
                                    && vertex.position.z * back > 0.f);
                    });

                return found;
            };

            for (auto side: {-1.f, 1.f})
            {
                check(has(CarPart::HeadLamp, side, -1.f));
                check(!has(CarPart::HeadLamp, side, 1.f));
                check(has(CarPart::TailLamp, side, 1.f));
                check(!has(CarPart::TailLamp, side, -1.f));
                check(has(CarPart::Glass, side, -1.f));
            }

            for (auto back: {-1.f, 1.f})
            {
                check(has(CarPart::LeftIndicator, -1.f, back));
                check(!has(CarPart::LeftIndicator, 1.f, back));
                check(has(CarPart::RightIndicator, 1.f, back));
                check(!has(CarPart::RightIndicator, -1.f, back));
            }
        });
};
} // namespace CarDetailTests
