#include "CoverMesh.h"

#include <eacp/Core/Maths/Vec.h>

#include <cmath>
#include <numbers>

namespace blendiny::Render
{
void CoverMesh::add(const CoverShape& cover)
{
    using eacp::Maths::Vec2;

    // The original keeps this far from the next plate.
    constexpr auto margin = 0.003f;
    constexpr auto shareOfPlate = 0.994f;
    constexpr auto iron = 1.f;
    constexpr auto cut = 0.f;

    auto firstVertex = (std::uint32_t) vertices.size();
    auto numCorners = (std::uint32_t) cover.cutRadii.size();
    auto turnCosine = std::cos(cover.turn);
    auto turnSine = std::sin(cover.turn);

    // `direction` is along x and z before the turn, and 1 long at the iron's edge.
    auto addVertex = [&](const Vec2& direction, float radius, float ironOrCut)
    {
        auto x = direction.x * radius;
        auto z = direction.y * radius;
        auto position = cover.middle
                        + Vec3 {x * turnCosine + z * turnSine,
                                0.f,
                                z * turnCosine - x * turnSine};
        auto acrossPlate = margin + shareOfPlate * (direction.x + 1.f) / 2.f;

        vertices.add({position,
                      {((float) cover.plate + acrossPlate) / numCoverPlates,
                       (direction.y + 1.f) / 2.f,
                       ironOrCut}});
        bounds.include(position);
    };

    addVertex({}, 0.f, iron);

    for (auto corner = std::uint32_t {}; corner < numCorners; ++corner)
    {
        auto angle =
            2.f * std::numbers::pi_v<float> * (float) corner / (float) numCorners;
        auto direction = Vec2 {std::cos(angle), -std::sin(angle)};

        addVertex(direction, cover.radius, iron);
        addVertex(direction, cover.radius, cut);
        addVertex(direction, cover.cutRadii[corner], cut);
    }

    for (auto corner = std::uint32_t {}; corner < numCorners; ++corner)
    {
        auto here = firstVertex + 1 + 3 * corner;
        auto next = firstVertex + 1 + 3 * ((corner + 1) % numCorners);

        for (auto index: {firstVertex,
                          here,
                          next,
                          here + 1,
                          here + 2,
                          next + 2,
                          here + 1,
                          next + 2,
                          next + 1})
            indices.add(index);
    }
}
} // namespace blendiny::Render
