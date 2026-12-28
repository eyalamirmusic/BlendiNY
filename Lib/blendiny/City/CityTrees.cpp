#include "CityTrees.h"

#include <blendiny/Shapes/LeafMask.h>
#include <blendiny/Shapes/LeafyTrees.h>

#include <cstddef>

namespace blendiny::City
{
namespace
{
using DrawnTree = Render::TreeInstance;
using ShapedTree = Shapes::TreeInstance;

static_assert(sizeof(DrawnTree) == sizeof(ShapedTree));
static_assert(offsetof(DrawnTree, position) == offsetof(ShapedTree, position));
static_assert(offsetof(DrawnTree, yaw) == offsetof(ShapedTree, yaw));
static_assert(offsetof(DrawnTree, scale) == offsetof(ShapedTree, scale));
static_assert(offsetof(DrawnTree, leafAndForm) == offsetof(ShapedTree, leaf));
static_assert(offsetof(DrawnTree, leafAndForm) + 3 * sizeof(std::int16_t)
              == offsetof(ShapedTree, crownForm));
static_assert(offsetof(DrawnTree, bark) == offsetof(ShapedTree, bark));

Render::TreeTemplate templateOf(const Shapes::TreeMesh& mesh)
{
    auto result = Render::TreeTemplate {};
    result.vertices.reserve(mesh.vertices.size());

    for (auto& [position, normal, shade, part, place]: mesh.vertices)
        result.addVertex(
            position, normal, shade, part == Shapes::TreePart::Leaf, place);

    result.indices = mesh.indices;
    return result;
}

Render::LeafImage imageOf(const Shapes::LeafMask& mask)
{
    auto image = Render::LeafImage {
        .size = Shapes::leafMaskSize, .numLevels = mask.levels.size(), .bytes = {}};

    for (auto& level: mask.levels)
        for (auto& [coverage, tone]: level.texels)
        {
            image.bytes.add(coverage);
            image.bytes.add(tone);
        }

    return image;
}
} // namespace

eacp::Vector<Render::TreeForm> treeForms()
{
    using World::CrownForm;
    auto forms = eacp::Vector<Render::TreeForm> {};

    for (auto crown: {CrownForm::OpenFan,
                      CrownForm::Ordinary,
                      CrownForm::Upright,
                      CrownForm::Broad})
        forms.add({templateOf(Shapes::treeTemplateOf(crown)),
                   templateOf(Shapes::farTreeTemplateOf(crown)),
                   templateOf(Shapes::leafyTreeTemplateOf(crown)),
                   imageOf(Shapes::leafMaskOf(crown))});

    return forms;
}

std::span<const std::byte>
    treeTileOf(const eacp::Vector<Shapes::TreeInstance>& trees)
{
    return std::as_bytes(std::span {trees.data(), trees.getSize()});
}
} // namespace blendiny::City
