#include <blendiny/Render/SignalShapes.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>

using namespace nano;

namespace SignalShapesTests
{
using namespace blendiny::Render;
using blendiny::Traffic::SignalLight;

namespace
{
Bounds boundsOf(const SignalShapes& shapes, SignalMount mount, int head = 0)
{
    auto bounds = Bounds {};

    for (const auto& vertex: shapes.vertices)
        if (vertex.mount() == mount && vertex.head() == head)
            bounds.include(vertex.position);

    return bounds;
}

Vec3 middleOfLamp(const SignalShapes& shapes, int head, SignalLight light)
{
    auto bounds = Bounds {};

    for (const auto& vertex: shapes.vertices)
        if (vertex.mount() == SignalMount::Head && vertex.head() == head
            && vertex.lamp() == signalLampOf(light))
            bounds.include(vertex.position);

    return (bounds.minimum + bounds.maximum) * 0.5f;
}
} // namespace

auto tSignalPole = test("SignalShapes/thePoleStandsUprightOnTheGround") = []
{
    const auto pole = boundsOf(makeSignalShapes(), SignalMount::Pole);

    check(pole.minimum.y == 0.f);
    check(std::abs(pole.maximum.y - shortPoleTop) < 0.1f);
    check(pole.maximum.x < 0.2f && pole.minimum.x > -0.2f);
};

auto tSignalArm = test("SignalShapes/theArmEndsAboveTheHeadItHolds") = []
{
    const auto shapes = makeSignalShapes();
    const auto arm = boundsOf(shapes, SignalMount::MastArm);
    const auto head = boundsOf(shapes, SignalMount::Head);

    check(std::abs(arm.maximum.x - MastArm::length) < 0.1f);

    const auto gap =
        mastPoleTop + arm.maximum.y - (head.maximum.y + hangingHeadRise);
    check(gap > 0.f && gap < 0.4f);
};

auto tSignalLamps = test("SignalShapes/redIsAboveYellowAboveGreen") = []
{
    const auto shapes = makeSignalShapes();

    for (auto head = 0; head < SignalPost::mostHeads; ++head)
    {
        const auto red = middleOfLamp(shapes, head, SignalLight::Red);
        const auto yellow = middleOfLamp(shapes, head, SignalLight::Yellow);
        const auto green = middleOfLamp(shapes, head, SignalLight::Green);

        check(red.y > yellow.y + 0.3f);
        check(yellow.y > green.y + 0.3f);

        for (const auto& lamp: {red, yellow, green})
            check(std::abs(lamp.x) < 0.01f && lamp.z > 0.2f);
    }
};

auto tSignalHeads = test("SignalShapes/bothHeadsAreAlike") = []
{
    const auto shapes = makeSignalShapes();
    const auto first = boundsOf(shapes, SignalMount::Head, 0);
    const auto second = boundsOf(shapes, SignalMount::Head, 1);

    check(first.minimum.y == second.minimum.y);
    check(first.maximum.y == second.maximum.y);
    check(first.maximum.y - first.minimum.y > 0.9f);
};

auto tSignalWinding = test("SignalShapes/trianglesFaceTheirNormals") = []
{
    const auto shapes = makeSignalShapes();
    check(shapes.indices.size() % 3 == 0);

    for (auto first = 0; first < shapes.indices.size(); first += 3)
    {
        const auto corner = [&](int index) -> const SignalVertex&
        { return shapes.vertices[(int) shapes.indices[first + index]]; };

        const auto& a = corner(0);
        const auto& b = corner(1);
        const auto& c = corner(2);
        const auto facing = cross(b.position - a.position, c.position - a.position);

        // The tip of the pole's cap has triangles without an area.
        if (length(facing) < 1.0e-7f)
            continue;

        check(dot(facing, unpackedNormal(a.normal)) > 0.f);
        check(a.mount() == b.mount() && a.mount() == c.mount());
        check(a.head() == b.head() && a.head() == c.head());
        check(a.lamp() == b.lamp() && a.lamp() == c.lamp());
    }
};

auto tSignalSize = test("SignalShapes/theShapeStaysSmall") = []
{
    const auto shapes = makeSignalShapes();
    check(shapes.vertices.size() < 1200);
    check(shapes.indices.size() / 3 < 1000);
};
} // namespace SignalShapesTests
