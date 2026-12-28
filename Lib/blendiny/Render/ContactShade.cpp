#include "ContactShade.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
constexpr auto tileSize = 4.f;

// A pixel past the edge stands for the one in the same place of the next tile, so
// that the 4 x 4 pixels still hold every direction once.
Float insideImage(const Float& texel, const Float& imageSize)
{
    auto pastStart = select(texel < 0.f, texel + tileSize, texel);
    return select(pastStart < imageSize, pastStart, pastStart - tileSize);
}
} // namespace

Float ContactShade::nearShare(const Float& depth)
{
    return 1.f - smoothstep(36.f, 106.f, depth);
}

void ContactShade::visit(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, contacts)
}

void ContactShade::set(const Texture& contactsOfScene)
{
    contacts = contactsOfScene;
}

Float4 ContactShade::smoothedAt(EACPModels::Blocks::ComposedProgram& program,
                                const SceneSurface& surface,
                                const Float2& pixel,
                                const Float3& position,
                                const SurfaceFacing& facing) const
{
    auto farthestFromPlane = surface.pixelSizeAt(position) - 0.02f * position.z();

    // The pixel's own weight is always 1.
    auto sum = load(contacts, toInt(pixel), 0);
    auto weights = program.constant(1.f);

    for (auto y = -2; y < 2; ++y)
        for (auto x = -2; x < 2; ++x)
        {
            if (x == 0 && y == 0)
                continue;

            auto texel = float2(
                insideImage(floor(pixel.x()) + (float) x, surface.imageSize.x()),
                insideImage(floor(pixel.y()) + (float) y, surface.imageSize.y()));
            auto away = surface.positionAt(texel + 0.5f) - position;
            auto fromPlane = abs(dot(facing.normal, away));
            auto weight = 1.f - smoothstep(0.f, 1.f, fromPlane / farthestFromPlane);

            sum = sum + load(contacts, toInt(texel), 0) * weight;
            weights = weights + weight;
        }

    return sum / weights;
}

Float3 ContactShade::fallOn(EACPModels::Blocks::ComposedProgram& program,
                            const Float3& radiance,
                            const SceneSurface& surface,
                            const Float2& pixel,
                            const Float3& position,
                            const SurfaceFacing& facing) const
{
    constexpr auto brightestLit = 0.56f;

    auto depth = -position.z();
    auto shaded = program.var(radiance);

    program.ifThen(
        depth < farthestShade,
        [&]
        {
            auto contact = smoothedAt(program, surface, pixel, position, facing);
            auto litByNearby =
                sqrt(clamp(radiance, 0.f, brightestLit)) * contact.xyz();

            shaded = radiance * exp(-contact.w()) + litByNearby * nearShare(depth);
        });

    return shaded.get();
}
} // namespace blendiny::Render
