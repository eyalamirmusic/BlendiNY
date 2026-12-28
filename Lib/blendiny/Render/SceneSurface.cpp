#include "SceneSurface.h"

#include <cmath>

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
// A resolved depth is that of the first sample, except on D3D12, where it is that
// of the nearest one.
eacp::Maths::Vec2 depthSampleOf(int sampleCount)
{
    constexpr auto pixelCentre = eacp::Maths::Vec2 {0.5f, 0.5f};
    constexpr auto firstOfFour = eacp::Maths::Vec2 {0.375f, 0.125f};

    return sampleCount == 4 ? firstOfFour : pixelCentre;
}

Float3 nearerInDepth(const Float3& first, const Float3& second)
{
    return select(abs(first.z()) < abs(second.z()), first, second);
}
} // namespace

void SceneSurface::visit(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, depth, imageSize, viewExtent, nearDistance, depthSample)
}

void SceneSurface::set(const Texture& scene, const EACPModels::SceneCamera& camera)
{
    const auto width = (float) scene.width();
    const auto height = (float) scene.height();
    const auto halfHeight = std::tan(camera.verticalFov / 2.f);

    depth = scene;
    imageSize = {width, height};
    viewExtent = {halfHeight * width / height, halfHeight};
    nearDistance = camera.nearPlane;
    depthSample = depthSampleOf(scene.sampleCount());
}

Float3 SceneSurface::positionAt(const Float2& pixel) const
{
    auto texel = floor(pixel);
    auto texelInside = min(max(texel, 0.f), imageSize - 1.f);
    auto isInside = all(texel == texelInside);
    auto stored = select(isInside, load(depth, toInt(texelInside), 0), 0.f);

    return positionAt(pixel,
                      nearDistance / max(stored, nearDistance / farthestDistance));
}

Float3 SceneSurface::positionAt(const Float2& pixel, const Float& distance) const
{
    auto across = (floor(pixel) + depthSample) / imageSize * 2.f - 1.f;
    auto ray =
        float3(across.x() * viewExtent.x(), -across.y() * viewExtent.y(), -1.f);

    return ray * distance;
}

Float SceneSurface::pixelSizeAt(const Float3& position) const
{
    constexpr auto smallestPixel = 1e-5f;
    return max(-2.f * position.z() * viewExtent.y() / imageSize.y(), smallestPixel);
}

SurfaceFacing SceneSurface::facingAt(const Float2& pixel,
                                     const Float3& position) const
{
    auto left = positionAt(float2(pixel.x() - 1.f, pixel.y()));
    auto right = positionAt(float2(pixel.x() + 1.f, pixel.y()));
    auto above = positionAt(float2(pixel.x(), pixel.y() - 1.f));
    auto below = positionAt(float2(pixel.x(), pixel.y() + 1.f));

    auto rightwards = nearerInDepth(right - position, position - left);
    auto upwards = nearerInDepth(above - position, position - below);

    auto depthChange = max(abs(rightwards.z()), abs(upwards.z()));
    auto slope = depthChange / pixelSizeAt(position);

    return {normalize(cross(rightwards, upwards)),
            1.f - smoothstep(4.f, 17.f, slope)};
}
} // namespace blendiny::Render
