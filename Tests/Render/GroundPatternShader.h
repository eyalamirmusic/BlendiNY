#pragma once

#include "FloatView.h"

#include <blendiny/Render/GroundPatterns.h>

namespace RenderTests
{
// Writes the albedo and the roughness that GroundPatterns gives to the ground, one
// place after the other. It is level until `bareNormal` says otherwise. The bare ground has a roughness of 0. With `showsNormal` at 1,
// the normal takes the albedo's place.
struct GroundPatternShader final : EACPModels::Blocks::ComposedProgram
{
    GroundPatternShader()
    {
        compile();
        showsNormal = 0.f;
        bareNormal = Vec3 {0.f, 1.f, 0.f};
        showSlab({}, {2.f, 0.f, 2.f});
    }

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override
    {
        EACP_GPU_FIELDS(visitor,
                        start,
                        stepRight,
                        stepDown,
                        albedo,
                        cover,
                        showsNormal,
                        bareNormal,
                        slabMiddle,
                        slabsPerMetre)
        ground.visit(visitor);
        ground.visitWithoutSamplers(visitor);
    }

    void define() override
    {
        using namespace eacp::GPU;
        using EACPModels::Blocks::FullscreenCornerVertex;

        auto corner = vertexInput(&FullscreenCornerVertex::position);
        setPosition(float4(corner, 0.f, 1.f));

        auto pixel = fragmentCoordinate().xy() - 0.5f;
        auto fromStart = stepRight * pixel.x() + stepDown * pixel.y();
        auto nothing = cover * 0.f;
        auto bare = blendiny::Render::GroundFinish {
            albedo * 1.f, bareNormal * 1.f, nothing, nothing};
        auto onSlab = (start + fromStart - slabMiddle) * slabsPerMetre * 2.f;
        auto finish = ground.laidOver(*this,
                                      bare,
                                      cover / 255.f,
                                      start + fromStart,
                                      fromStart,
                                      float2(onSlab.x(), onSlab.z()));

        setFragment(float4(mix(finish.albedo, finish.unitNormal, showsNormal),
                           finish.roughness));
    }

    // Square pixels along a direction of length 1.
    void lookAlong(const Vec3& from, const Vec3& direction, float pixel)
    {
        start = from;
        stepRight = direction * pixel;
        stepDown = Vec3 {-direction.z, 0.f, direction.x} * pixel;
    }

    // The one slab whose joints show. In world metres.
    void showSlab(const Vec3& middle, const Vec3& size)
    {
        slabMiddle = middle;
        slabsPerMetre = Vec3 {1.f / size.x, 0.f, 1.f / size.z};
    }

    eacp::GPU::Uniform<eacp::GPU::Float3> start;
    eacp::GPU::Uniform<eacp::GPU::Float3> stepRight;
    eacp::GPU::Uniform<eacp::GPU::Float3> stepDown;
    eacp::GPU::Uniform<eacp::GPU::Float3> albedo;
    eacp::GPU::Uniform<eacp::GPU::Float> cover;
    eacp::GPU::Uniform<eacp::GPU::Float> showsNormal;
    eacp::GPU::Uniform<eacp::GPU::Float3> bareNormal;
    eacp::GPU::Uniform<eacp::GPU::Float3> slabMiddle;
    eacp::GPU::Uniform<eacp::GPU::Float3> slabsPerMetre;
    blendiny::Render::GroundPatterns ground;
};
} // namespace RenderTests
