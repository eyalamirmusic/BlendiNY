#pragma once

#include "LightUniforms.h"
#include "Mesh.h"
#include "ShadowUniforms.h"

namespace blendiny::Render
{
struct TreeVertex
{
    // In the template's own space, with the foot of the trunk at the origin.
    Vec3 position;

    // Octahedral: packedNormal().
    eacp::GPU::SNorm16x2 normal;

    // The factor on the instance's colour, then 1 for leaf or 0 for bark. The rest
    // is read up close only: the place in the LeafImage, or on bark the share of
    // the way around it and then how furrowed it is.
    eacp::GPU::UNorm8x4 shadeAndLeaf;
};

// A template point p belongs at position + rotationY(yaw) * (scale * p), turning
// as three.js's makeRotationY does.
struct TreeInstance
{
    int form() const { return leafAndForm.values[3]; }

    // World metres.
    Vec3 position;
    float yaw = 0.f;
    Vec3 scale {1.f, 1.f, 1.f};

    // Linear, then the index of the tree's TreeForm as a plain integer.
    eacp::GPU::SNorm16x4 leafAndForm;

    // Linear; the fourth is unused.
    eacp::GPU::UNorm8x4 bark;
};

static_assert(sizeof(TreeInstance) == 40);

enum class TreeDetail
{
    // Limbs, twigs and leaf cards.
    Close,

    // Solid crowns.
    Near,
    Far
};

// Each tree changes template over a stretch of its own between these, in metres
// from the eye to its foot, so that a wood never changes all at once.
inline constexpr auto nearestTreeChange = 205.f;
inline constexpr auto farthestTreeChange = 240.f;

// Along it, a growing share of the tree's pixels show the far template.
inline constexpr auto treeChangeLength = 16.f;

// The same from close to near, for forms that have a close template. A tree ends
// this change before it starts the other.
inline constexpr auto nearestCloseTreeChange = 190.f;
inline constexpr auto farthestCloseTreeChange = 220.f;
inline constexpr auto closeTreeChangeLength = 14.f;

// Metres from the eye at which a tree starts to change from close to near.
float closeTreeChangeStart(const TreeInstance& tree);

// Metres towards the sun for a tree of scale 1. What stands closer to a leaf does
// not shade it, so that a crown may cast the shadow of its other template.
inline constexpr auto leafShadowGap = 1.5f;

inline constexpr auto treeInstanceSlot = 1;

enum class TreeLeaves
{
    Solid,
    Cards
};

// The ellipsoid around a form's leaves, in template space.
struct CrownShape
{
    float radius = 1.f;
    float middle = 0.f;
    float halfHeight = 1.f;
};

// Writes linear radiance, for a SceneTarget. Trees that belong to another detail
// shrink to nothing.
struct TreeShader final : EACPModels::Blocks::ComposedProgram
{
    // Cards draw TreeDetail::Close, and need every sample of a pixel counted.
    TreeShader(TreeLeaves leavesToDraw, int samplesPerPixel);

    void setDetail(TreeDetail detail);

    void setForm(const CrownShape& shape, bool hasCloseTemplate);

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> viewProjection;
    eacp::GPU::Uniform<eacp::GPU::Float3> eye;

    // Of cards only.
    eacp::GPU::Uniform<eacp::GPU::Texture2D> leafImage;

    LightUniforms light;
    ShadowUniforms shadow;

private:
    // Metres towards the sun from a template point to the outside of its crown.
    eacp::GPU::Float sunPathInCrown(const eacp::GPU::Float3& templatePoint,
                                    const eacp::GPU::Float3& scale,
                                    const eacp::GPU::Float& yaw) const;

    // Keeps the samples of the pixel that a sharp edge would cover, and returns
    // the share to discard below 0.
    eacp::GPU::Float cutToCoverage(const eacp::GPU::Float& coverage);

    TreeLeaves leaves;
    int sampleCount = 1;

    eacp::GPU::Uniform<eacp::GPU::Float> drawsNearTrees;
    eacp::GPU::Uniform<eacp::GPU::Float> changesUpClose;

    // The parts of a CrownShape, in order.
    eacp::GPU::Uniform<eacp::GPU::Float3> crown;
};

// Whether a tree with a close template casts the shadow of its leaf cards, halfway
// through its change.
bool castsCloseShadow(const TreeInstance& tree, const Vec3& eye);

// Depth only, for a ShadowSource. Every tree casts, at any distance.
struct TreeCasterShader final : eacp::GPU::ShaderProgram
{
    explicit TreeCasterShader(TreeLeaves leavesToCast);

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> lightViewProjection;

    // Of solid leaves only: while `leavesOutClose` is 1, trees for which
    // castsCloseShadow() holds shrink to nothing.
    eacp::GPU::Uniform<eacp::GPU::Float3> eye;
    eacp::GPU::Uniform<eacp::GPU::Float> leavesOutClose;

    // Of cards only.
    eacp::GPU::Uniform<eacp::GPU::Texture2D> leafImage;

private:
    TreeLeaves leaves;
};
} // namespace blendiny::Render
