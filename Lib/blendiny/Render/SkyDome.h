#pragma once

#include "SkyUniforms.h"

#include <blendiny/World/SkyPhoto.h>

namespace blendiny::Render
{
using eacp::Maths::Mat4;

// The sky of a clear afternoon with photographed clouds, for a SceneTarget.
struct SkyShader final : eacp::GPU::ShaderProgram
{
    SkyShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    // The view ray through (x, y) of clip space is
    // rayAtCentre + rayPerX * x + rayPerY * y, of any length.
    eacp::GPU::Uniform<eacp::GPU::Float3> rayAtCentre;
    eacp::GPU::Uniform<eacp::GPU::Float3> rayPerX;
    eacp::GPU::Uniform<eacp::GPU::Float3> rayPerY;

    SkyUniforms sky;

    eacp::GPU::Uniform<eacp::GPU::Texture2D> photo;
    eacp::GPU::Uniform<eacp::GPU::SamplerBinding> photoSampler;

    // Turns the photo about the vertical, in whole turns.
    eacp::GPU::Uniform<eacp::GPU::Float> photoTurn;

    // The real sun's angle from straight up, 1 at the horizon, and how far down
    // the photo its sun is.
    eacp::GPU::Uniform<eacp::GPU::Float> sunPitch;
    eacp::GPU::Uniform<eacp::GPU::Float> photoSunPitch;

private:
    struct Clouds
    {
        eacp::GPU::Float3 radiance;
        eacp::GPU::Float cover;
    };

    Clouds cloudsTowards(const eacp::GPU::Float3& ray) const;
    eacp::GPU::Float2 photoPlaceOf(const eacp::GPU::Float3& ray) const;
    eacp::GPU::Float3 sunDiscTowards(const eacp::GPU::Float3& ray) const;
};

// The sky behind everything. Main thread only.
class SkyDome
{
public:
    // The sample count of the SceneTarget to draw into.
    explicit SkyDome(int sampleCount,
                     const World::SkyPhoto& photo = World::SkyPhoto::embedded());

    // Of the next draw(). Until set, the light at street level.
    void setLight(const Light& light);

    // Fills what no geometry covers, before or after the geometry is drawn;
    // after is cheaper. The pass must come from SceneTarget::beginPass(), and the
    // projection from Mat4::perspectiveReversedZ.
    void draw(eacp::GPU::RenderPass& pass, const Mat4& viewProjection);

private:
    void placePhoto(const World::SkyPhoto& photo);

    eacp::GPU::Texture photoTexture;
    SkyShader shader;
};
} // namespace blendiny::Render
