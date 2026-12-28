#include "SignalShapes.h"

#include "ShapeSurfaces.h"

#include <array>
#include <cmath>
#include <numbers>

namespace blendiny::Render
{
using Traffic::SignalLight;

namespace
{
constexpr auto pi = std::numbers::pi_v<float>;

constexpr auto amberPaint = 0xf5b430u;
constexpr auto amberEdge = 0xb77927u;
constexpr auto amberBack = 0xc8892du;
constexpr auto blackPaint = 0x202926u;
constexpr auto facePlate = 0x292a22u;
constexpr auto visorInside = 0x151918u;
constexpr auto fitting = 0x727671u;
constexpr auto darkFitting = 0x3c4546u;

struct SignalLens
{
    SignalLight light = SignalLight::Red;
    std::uint32_t unlitColour = 0;
    float height = 0.f;
};

constexpr auto middleLensHeight = 3.973f;
constexpr auto lensSpacing = 0.327f;

constexpr auto lenses = std::array {
    SignalLens {SignalLight::Red, 0x29110fu, middleLensHeight + lensSpacing},
    SignalLens {SignalLight::Yellow, 0x241e11u, middleLensHeight},
    SignalLens {SignalLight::Green, 0x0d1f1du, middleLensHeight - lensSpacing}};

class SignalBuilder final : ShapeSurfaces
{
public:
    SignalShapes build()
    {
        addPole();
        addMastArm();

        for (auto index = 0; index < SignalPost::mostHeads; ++index)
        {
            head = index;
            addBracket();
            addHead();
        }

        return std::move(shapes);
    }

private:
    std::uint32_t addVertex(const Vec3& position, const Vec3& normal) override
    {
        const auto srgb = Color::fromRGB(colour);

        shapes.vertices.add(
            {position,
             packedNormal(normal),
             eacp::GPU::UNorm8x4::fromFloats(srgb.r, srgb.g, srgb.b, 1.f),
             {{(std::uint8_t) mount,
               (std::uint8_t) head,
               lamp,
               (std::uint8_t) finish}}});

        return (std::uint32_t) shapes.vertices.size() - 1;
    }

    void paint(std::uint32_t newColour)
    {
        finish = SignalFinish::Own;
        colour = newColour;
    }

    void useSteel() { finish = SignalFinish::Steel; }

    void addTriangle(std::uint32_t a, std::uint32_t b, std::uint32_t c) override
    {
        shapes.indices.add({a, b, c});
    }

    void addPole()
    {
        constexpr auto sides = 8;
        constexpr auto rings =
            std::array {ProfileRing {SignalPost::poleRadius, 0.f},
                        ProfileRing {SignalPost::poleRadius, 0.22f},
                        ProfileRing {0.164f, 0.27f},
                        ProfileRing {0.113f, 0.46f},
                        ProfileRing {0.105f, 0.52f},
                        ProfileRing {0.088f, shortPoleTop - 0.08f},
                        ProfileRing {0.11f, shortPoleTop - 0.07f},
                        ProfileRing {0.11f, shortPoleTop},
                        ProfileRing {0.f, shortPoleTop + 0.07f}};
        mount = SignalMount::Pole;
        useSteel();
        addTurned(rings, sides);
    }

    // Heights are below the pole's top.
    void addMastArm()
    {
        constexpr auto length = MastArm::length;
        constexpr auto end = -0.176f;
        constexpr auto hinge = -2.076f;
        constexpr auto armSides = 6;

        mount = SignalMount::MastArm;
        useSteel();
        addRod({0.f, hinge, 0.f},
               {0.765f * length, end - 0.246f, 0.f},
               0.044f,
               armSides);
        addRod({0.76f * length, end - 0.256f, 0.f},
               {0.88f * length, end - 0.051f, 0.f},
               0.043f,
               armSides);
        addRod({0.875f * length, end - 0.058f, 0.f},
               {length, end, 0.f},
               0.043f,
               armSides);

        paint(fitting);
        addBox({0.f, hinge, 0.f}, {0.25f, 0.156f, 0.25f});
        addBox({0.f, end, 0.f}, {0.23f, 0.122f, 0.23f});

        for (auto side: {-1.f, 1.f})
            addRod({0.f, end, side * 0.082f}, {length, end, 0.f}, 0.015f, 3);

        addBox({length, end, 0.f}, {0.166f, 0.087f, 0.13f});

        paint(darkFitting);
        addBox({length, end - 0.09f, 0.f}, {0.1f, 0.13f, 0.1f});
    }

    void addBracket()
    {
        mount = SignalMount::Bracket;
        useSteel();
        addBox({0.5f, 4.46f, 0.f}, {1.f, 0.068f, 0.079f});
        addRod({0.f, 3.574f, 0.f}, {1.f, 3.574f, 0.f}, 0.041f, 6);
    }

    void addHead()
    {
        constexpr auto middle = 3.977f;

        mount = SignalMount::Head;
        paint(amberPaint);
        addBox({0.f, middle, 0.084f}, {0.346f, 1.022f, 0.266f});

        paint(amberBack);
        addBox({0.f, middle, -0.063f}, {0.225f, 0.909f, 0.067f});

        paint(amberEdge);

        for (auto joint: {3.809f, 4.137f})
            addBox({0.f, joint, 0.085f}, {0.358f, 0.021f, 0.275f});

        paint(facePlate);
        addBox({0.f, middle, 0.222f}, {0.324f, 0.985f, 0.024f});

        for (const auto& lens: lenses)
        {
            addLens(lens);
            addVisor(lens.height);
        }
    }

    void addLens(const SignalLens& lens)
    {
        constexpr auto radius = 0.128f;
        constexpr auto sides = 12;
        constexpr auto front = Vec3 {0.f, 0.f, 1.f};

        paint(lens.unlitColour);
        lamp = signalLampOf(lens.light);

        const auto centre = Vec3 {0.f, lens.height, 0.24f};
        const auto first = (std::uint32_t) shapes.vertices.size();

        for (auto side = 0; side < sides; ++side)
        {
            const auto angle = 2.f * pi * (float) side / (float) sides;
            addVertex(centre + Vec3 {std::cos(angle), std::sin(angle), 0.f} * radius,
                      front);
        }

        for (auto side = 1u; side + 1 < sides; ++side)
            addTriangle(first, first + side, first + side + 1);

        lamp = noSignalLamp;
    }

    // Half a tube over a lens, seen from outside and from below.
    void addVisor(float height)
    {
        constexpr auto radius = 0.148f;
        constexpr auto back = 0.234f;
        constexpr auto front = 0.414f;
        constexpr auto sides = 6;

        for (auto facing: {1.f, -1.f})
        {
            paint(facing > 0.f ? blackPaint : visorInside);
            const auto first = (std::uint32_t) shapes.vertices.size();

            for (auto side = 0; side <= sides; ++side)
            {
                const auto share = (float) side / (float) sides;
                const auto angle = pi * (facing > 0.f ? share : 1.f - share);
                const auto outwards = Vec3 {std::cos(angle), std::sin(angle), 0.f};
                const auto foot = outwards * radius + Vec3 {0.f, height, 0.f};

                addVertex(foot + Vec3 {0.f, 0.f, back}, outwards * facing);
                addVertex(foot + Vec3 {0.f, 0.f, front}, outwards * facing);
            }

            stitch(first, sides);
        }
    }

    SignalShapes shapes;
    SignalMount mount = SignalMount::Pole;
    SignalFinish finish = SignalFinish::Own;
    int head = 0;
    std::uint8_t lamp = noSignalLamp;
    std::uint32_t colour = 0;
};
} // namespace

SignalShapes makeSignalShapes()
{
    return SignalBuilder {}.build();
}
} // namespace blendiny::Render
