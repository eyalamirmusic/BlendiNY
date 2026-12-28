#include "ShapeSurfaces.h"

#include <cmath>
#include <numbers>

namespace blendiny::Render
{
namespace
{
// Unit vectors, of which `forward` is a cross b.
struct SurfaceAxes
{
    static SurfaceAxes along(const Vec3& forward)
    {
        const auto helper =
            std::abs(forward.y) < 0.9f ? Vec3 {0.f, 1.f, 0.f} : Vec3 {1.f, 0.f, 0.f};
        const auto a = normalize(cross(helper, forward));
        return {a, cross(forward, a)};
    }

    Vec3 towardsSide(int side, int sides) const
    {
        constexpr auto fullTurn = 2.f * std::numbers::pi_v<float>;
        const auto angle = fullTurn * (float) side / (float) sides;
        return a * std::cos(angle) + b * std::sin(angle);
    }

    Vec3 a;
    Vec3 b;
};
} // namespace

void ShapeSurfaces::addQuad(const std::array<Vec3, 4>& corners, const Vec3& normal)
{
    const auto a = addVertex(corners[0], normal);
    const auto b = addVertex(corners[1], normal);
    const auto c = addVertex(corners[2], normal);
    const auto d = addVertex(corners[3], normal);
    addTriangle(a, b, c);
    addTriangle(a, c, d);
}

void ShapeSurfaces::addSide(const Vec3& centre,
                            const Vec3& outwards,
                            const Vec3& right,
                            const Vec3& up)
{
    const auto middle = centre + outwards;
    addQuad({middle - right - up,
             middle + right - up,
             middle + right + up,
             middle - right + up},
            normalize(outwards));
}

void ShapeSurfaces::addBox(const Vec3& centre, const Vec3& size)
{
    const auto half = size * 0.5f;

    for (auto sign: {-1.f, 1.f})
    {
        addSide(centre,
                {sign * half.x, 0.f, 0.f},
                {0.f, 0.f, -sign * half.z},
                {0.f, half.y, 0.f});
        addSide(centre,
                {0.f, 0.f, sign * half.z},
                {sign * half.x, 0.f, 0.f},
                {0.f, half.y, 0.f});
        addSide(centre,
                {0.f, sign * half.y, 0.f},
                {half.x, 0.f, 0.f},
                {0.f, 0.f, -sign * half.z});
    }
}

void ShapeSurfaces::addRod(const Vec3& from, const Vec3& to, float radius, int sides)
{
    const auto length = eacp::Maths::length(to - from);
    addTurned(std::array {ProfileRing {radius, 0.f}, ProfileRing {radius, length}},
              sides,
              from,
              normalize(to - from));
}

void ShapeSurfaces::addTurned(std::span<const ProfileRing> rings,
                              int sides,
                              const Vec3& foot,
                              const Vec3& axis)
{
    const auto axes = SurfaceAxes::along(axis);

    for (auto band = 0; band + 1 < (int) rings.size(); ++band)
    {
        const auto& lower = rings[band];
        const auto& upper = rings[band + 1];
        const auto rise = upper.height - lower.height;
        const auto narrowing = lower.radius - upper.radius;
        auto first = std::uint32_t {0};

        for (auto side = 0; side <= sides; ++side)
        {
            const auto outwards = axes.towardsSide(side, sides);
            const auto normal = normalize(outwards * rise + axis * narrowing);

            const auto low = addVertex(
                foot + outwards * lower.radius + axis * lower.height, normal);
            addVertex(foot + outwards * upper.radius + axis * upper.height, normal);

            if (side == 0)
                first = low;
        }

        stitch(first, sides);
    }
}

void ShapeSurfaces::stitch(std::uint32_t first, int numQuads)
{
    for (auto quad = 0; quad < numQuads; ++quad)
    {
        const auto a = first + 2 * (std::uint32_t) quad;
        addTriangle(a, a + 2, a + 3);
        addTriangle(a, a + 3, a + 1);
    }
}
} // namespace blendiny::Render
