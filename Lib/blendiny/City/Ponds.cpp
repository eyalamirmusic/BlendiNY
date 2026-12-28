#include "Ponds.h"

#include <blendiny/World/Surface.h>

#include <algorithm>
#include <array>
#include <utility>

namespace blendiny::City
{
namespace
{
using Shapes::GroundVertex;

struct NamedPond
{
    bool contains(World::PointXZ point) const
    {
        return point.x >= lowest.x && point.x <= highest.x && point.z >= lowest.z
               && point.z <= highest.z;
    }

    World::PointXZ lowest;
    World::PointXZ highest;
    float tannin;
};

constexpr auto tanninElsewhere = 0.69f;

constexpr auto reservoir = NamedPond {{-1380.f, -8179.f}, {-689.f, -7338.f}, 0.04f};
constexpr auto conservatoryWater =
    NamedPond {{-690.f, -6455.f}, {-615.f, -6311.f}, 0.31f};
constexpr auto thePool = NamedPond {{-1504.f, -8649.f}, {-1344.f, -8528.f}, 0.88f};
constexpr auto theLake = NamedPond {{-1308.f, -6670.f}, {-823.f, -6117.f}, 0.98f};

constexpr auto namedPonds =
    std::array {reservoir, conservatoryWater, thePool, theLake};

bool isPond(const GroundVertex& vertex)
{
    return vertex.surface == (int) World::Surface::Water;
}

std::uint32_t addPondVertex(Render::Mesh& ponds, const GroundVertex& vertex)
{
    auto tannin = tanninOfWaterAt({vertex.x, vertex.z});

    return ponds.addVertex({vertex.x, vertex.y, vertex.z},
                           {vertex.normalX, vertex.normalY, vertex.normalZ},
                           {tannin, 0.f, 0.f, 1.f});
}
} // namespace

float tanninOfWaterAt(World::PointXZ point)
{
    for (auto& pond: namedPonds)
        if (pond.contains(point))
            return pond.tannin;

    return tanninElsewhere;
}

GroundWithPonds separatePonds(Shapes::GroundMesh ground)
{
    if (std::ranges::none_of(ground.vertices, isPond))
    {
        ground.kerbs.clear();
        return {std::move(ground), {}};
    }

    auto separated = GroundWithPonds {};
    auto& [dryGround, ponds] = separated;
    auto newIndices = eacp::Vector<std::uint32_t> {};
    newIndices.reserve(ground.vertices.size());

    for (auto& vertex: ground.vertices)
    {
        if (isPond(vertex))
        {
            newIndices.add(addPondVertex(ponds, vertex));
            continue;
        }

        newIndices.add((std::uint32_t) dryGround.vertices.size());
        dryGround.vertices.add(vertex);
    }

    for (auto index: ground.indices)
    {
        auto& indices =
            isPond(ground.vertices[(int) index]) ? ponds.indices : dryGround.indices;
        indices.add(newIndices[(int) index]);
    }

    return separated;
}
} // namespace blendiny::City
