#pragma once

#include <blendiny/World/Terrain.h>
#include <blendiny/World/Tile.h>

#include <eacp/Core/Maths/Vec.h>

#include <array>
#include <cstdint>

namespace blendiny::Shapes
{
using eacp::Maths::Vec3;

// Blendi's random numbers for one tree, which depend only on where it stands.
class TreeRandom
{
public:
    explicit TreeRandom(World::PointXZ position);

    // From 0 up to 1.
    double next();

private:
    std::uint32_t state = 0;
};

// Laid out for an instance buffer. Place a template point p at
// position + rotationY(yaw) * (scale * p), turning as World/Angles.h does.
struct TreeInstance
{
    Vec3 leafColour() const;
    Vec3 barkColour() const;
    World::CrownForm crown() const { return (World::CrownForm) crownForm; }

    // World metres, where the trunk meets the ground.
    Vec3 position;
    float yaw = 0.f;
    Vec3 scale;

    // Linear, as signed normalized 16-bit values.
    std::array<std::int16_t, 3> leaf {};
    std::int16_t crownForm = 0;

    // Linear, as unsigned normalized 8-bit values. The fourth is unused.
    std::array<std::uint8_t, 4> bark {};
};

static_assert(sizeof(TreeInstance) == 40);

// `groundHeight` is in world metres.
TreeInstance treeInstanceOf(const World::Tree& tree, float groundHeight);

// One per tree, standing on the tile's own surfaces. Grouped by crown form, in
// the order of World::CrownForm, and in the tile's order within a form.
eacp::Vector<TreeInstance> treeInstancesOf(const World::Tile& tile,
                                           const World::Terrain& terrain);

// The height of template space, which a tree's scale turns into its own height.
// The meshes stop short of it, at their form's limits.
inline constexpr auto treeTemplateHeight = 8.8f;

// In template space, whose origin is the middle of the trunk at the ground.
struct TreeFormLimits
{
    float trunkTop = 0.f;
    float crownTop = 0.f;
    float crownRadius = 0.f;
};

TreeFormLimits treeFormLimits(World::CrownForm form);

enum class TreePart
{
    Trunk,
    Leaf
};

struct TreeVertex
{
    Vec3 position;
    Vec3 normal;

    // Multiplies the instance's colour: 1 in the open, less underneath and
    // inside.
    float shade = 1.f;
    TreePart part = TreePart::Trunk;

    // Of leafyTreeTemplateOf() only, from 0 to 1. On a leaf, the place in the
    // LeafMask. On wood, the share of the way around it, then how furrowed it is.
    eacp::Maths::Vec2 place {};
};

// Triangles wind counter-clockwise seen from outside.
struct TreeMesh
{
    eacp::Vector<TreeVertex> vertices;
    eacp::Vector<std::uint32_t> indices;
};

// Closed solids that overlap.
TreeMesh treeTemplateOf(World::CrownForm form);

// A single crown on a spike of a trunk, for trees beyond about 220 metres.
TreeMesh farTreeTemplateOf(World::CrownForm form);
} // namespace blendiny::Shapes
