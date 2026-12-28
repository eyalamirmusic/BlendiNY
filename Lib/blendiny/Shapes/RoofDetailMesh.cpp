#include "RoofDetailMesh.h"

namespace blendiny::Shapes
{
void RoofDetailMesh::addFace(std::initializer_list<Vec3> corners, SrgbColour colour)
{
    auto* corner = corners.begin();
    auto normal =
        eacp::Maths::normalize(cross(corner[1] - corner[0], corner[2] - corner[0]));
    auto firstVertex = (std::uint32_t) vertices.size();

    for (auto& position: corners)
        vertices.add({position, normal, colour});

    for (auto last = 2u; last < corners.size(); ++last)
        for (auto index: {0u, last - 1u, last})
            indices.add(firstVertex + index);
}

void RoofDetailMesh::addTriangle(const RoofDetailVertex& a,
                                 const RoofDetailVertex& b,
                                 const RoofDetailVertex& c)
{
    for (auto* vertex: {&a, &b, &c})
    {
        indices.add((std::uint32_t) vertices.size());
        vertices.add(*vertex);
    }
}
} // namespace blendiny::Shapes
