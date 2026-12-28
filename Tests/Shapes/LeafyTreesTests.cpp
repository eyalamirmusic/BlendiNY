#include <blendiny/Shapes/LeafMask.h>
#include <blendiny/Shapes/LeafyTrees.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>

using namespace nano;

namespace LeafyTreesTests
{
using namespace blendiny;
using eacp::Maths::Vec3;
using Shapes::TreePart;
using World::CrownForm;

constexpr auto allForms = std::array {
    CrownForm::OpenFan, CrownForm::Ordinary, CrownForm::Upright, CrownForm::Broad};

float fromAxis(const Vec3& point)
{
    return std::hypot(point.x, point.z);
}

template <typename Value>
float highestOf(const Shapes::TreeMesh& mesh, TreePart part, const Value& value)
{
    auto highest = -100.f;

    for (auto& vertex: mesh.vertices)
        if (vertex.part == part)
            highest = std::max(highest, value(vertex));

    return highest;
}

auto tLeafyTrunk = test("LeafyTrees/theTrunkStandsOnTheGroundAsTheNearOneDoes") = []
{
    constexpr auto justAboveTheGround = 0.1f;

    for (auto form: allForms)
    {
        auto footOf = [&](const Shapes::TreeMesh& mesh)
        {
            auto depth = 0.f;
            auto radius = 0.f;

            for (auto& vertex: mesh.vertices)
                if (vertex.position.y < justAboveTheGround)
                {
                    check(vertex.part == TreePart::Trunk);
                    depth = std::max(depth, -vertex.position.y);
                    radius = std::max(radius, fromAxis(vertex.position));
                }

            return std::array {depth, radius};
        };

        auto leafy = footOf(Shapes::leafyTreeTemplateOf(form));
        auto near = footOf(Shapes::treeTemplateOf(form));

        check(leafy[0] > 0.1f);
        check(std::abs(leafy[0] - near[0]) < 1e-4f);
        check(std::abs(leafy[1] - near[1]) < 1e-4f);
    }
};

auto tLeafyCrown = test("LeafyTrees/theCrownFillsTheReachAndTopOfItsForm") = []
{
    constexpr auto rounding = 0.001f;

    for (auto form: allForms)
    {
        auto limits = Shapes::treeFormLimits(form);
        auto mesh = Shapes::leafyTreeTemplateOf(form);

        for (auto& [position, normal, shade, part, place]: mesh.vertices)
        {
            check(fromAxis(position) <= limits.crownRadius + rounding);
            check(position.y <= limits.crownTop + rounding);

            if (part == TreePart::Leaf)
                check(position.y >= limits.trunkTop - rounding);
        }

        auto reach =
            highestOf(mesh,
                      TreePart::Leaf,
                      [](auto& vertex) { return fromAxis(vertex.position); });
        auto top = highestOf(
            mesh, TreePart::Leaf, [](auto& vertex) { return vertex.position.y; });

        check(reach > 0.93f * limits.crownRadius);
        check(top > limits.crownTop - 0.35f);
    }
};

auto tLeafySize = test("LeafyTrees/templatesStayWithinTheirTriangles") = []
{
    for (auto form: allForms)
    {
        auto mesh = Shapes::leafyTreeTemplateOf(form);
        auto triangles = mesh.indices.size() / 3;

        std::printf("%d triangles, %d vertices\n", triangles, mesh.vertices.size());
        check(triangles > 800);
        check(triangles <= 2600);
        check(std::ranges::all_of(mesh.indices,
                                  [&](std::uint32_t index)
                                  { return (int) index < mesh.vertices.size(); }));
    }
};

auto tLeafyNormals = test("LeafyTrees/leavesLeanAwayFromTheMiddleOfTheCrown") = []
{
    for (auto form: allForms)
    {
        auto limits = Shapes::treeFormLimits(form);
        auto middle = Vec3 {0.f, 0.5f * (limits.trunkTop + limits.crownTop), 0.f};
        auto numLeaves = 0;
        auto numOutwards = 0;

        for (auto& vertex: Shapes::leafyTreeTemplateOf(form).vertices)
        {
            check(std::abs(length(vertex.normal) - 1.f) < 1e-3f);
            check(vertex.shade > 0.25f && vertex.shade <= 1.f);
            check(vertex.place.x >= 0.f && vertex.place.x <= 1.f);
            check(vertex.place.y >= 0.f && vertex.place.y <= 1.f);

            if (vertex.part == TreePart::Leaf)
            {
                ++numLeaves;
                numOutwards += dot(vertex.normal, vertex.position - middle) > 0.f;
            }
        }

        check(numOutwards > numLeaves * 85 / 100);
    }
};

auto tLeafyWood = test("LeafyTrees/woodFacesOutward") = []
{
    for (auto form: allForms)
    {
        auto mesh = Shapes::leafyTreeTemplateOf(form);

        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto& a = mesh.vertices[(int) mesh.indices[first]];
            auto& b = mesh.vertices[(int) mesh.indices[first + 1]];
            auto& c = mesh.vertices[(int) mesh.indices[first + 2]];

            if (a.part == TreePart::Trunk)
                check(dot(cross(b.position - a.position, c.position - a.position),
                          a.normal + b.normal + c.normal)
                      > 0.f);
        }
    }
};

auto tLeafMaskLevels = test("LeafMask/leavesDoNotThinOutInSmallerLevels") = []
{
    for (auto form: allForms)
    {
        auto mask = Shapes::leafMaskOf(form);
        auto share = mask.levels[0].shareKept();
        auto size = Shapes::leafMaskSize;

        std::printf("leaves cover %.3f of a card\n", share);
        check(share > 0.35f && share < 0.75f);
        check(mask.levels.size() == 9);

        for (auto& level: mask.levels)
        {
            check(level.size == size);
            check(level.texels.size() == size * size);
            check(level.shareKept() >= share);

            // One texel more or less is a large share of the smallest levels.
            if (size >= 8)
                check(level.shareKept() < share + 0.05f);

            size /= 2;
        }
    }
};

auto tLeafMaskBorder = test("LeafMask/noLeafIsCutByTheEdgeOfItsCard") = []
{
    for (auto form: allForms)
    {
        auto mask = Shapes::leafMaskOf(form);
        auto& level = mask.levels[0];
        auto last = level.size - 1;

        for (auto step = 0; step < level.size; ++step)
        {
            check(level.at(step, 0).coverage == 0);
            check(level.at(step, last).coverage == 0);
            check(level.at(0, step).coverage == 0);
            check(level.at(last, step).coverage == 0);
        }
    }
};
} // namespace LeafyTreesTests
