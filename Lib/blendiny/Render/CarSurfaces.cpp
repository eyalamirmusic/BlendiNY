#include "CarSurfaces.h"

#include <algorithm>

namespace blendiny::Render
{
namespace
{
Vec3 unitOr(const Vec3& vector, const Vec3& fallback)
{
    constexpr auto shortest = 1e-12f;
    const auto size = length(vector);
    return size > shortest ? vector * (1.f / size) : normalize(fallback);
}

Vec3 slopeNormal(const CarSurfaces::Surface& surface, float u, float v)
{
    constexpr auto reach = 0.01f;
    const auto lowU = std::max(u - reach, 0.f);
    const auto highU = std::min(u + reach, 1.f);
    const auto lowV = std::max(v - reach, 0.f);
    const auto highV = std::min(v + reach, 1.f);

    return cross(surface(highU, v) - surface(lowU, v),
                 surface(u, highV) - surface(u, lowV));
}
} // namespace

CarSurfaces::CarSurfaces(eacp::Vector<CarVertex>& verticesToUse,
                         eacp::Vector<std::uint32_t>& indicesToUse,
                         Indices indicesToAdd)
    : vertices(verticesToUse)
    , indices(indicesToUse)
    , wantedIndices(indicesToAdd)
    , firstVertex(verticesToUse.size())
{
}

void CarSurfaces::addVertex(const CarFinish& finish,
                            const Vec3& position,
                            const Vec3& unitNormal,
                            float glassTint,
                            const Vec3& axleOrPlaceOnPane)
{
    const auto colour = Color::fromRGB(finish.colour);

    vertices.add({.position = position,
                  .normal = packedNormal(unitNormal),
                  .colour = eacp::GPU::UNorm8x4::fromFloats(
                      colour.r, colour.g, colour.b, glassTint),
                  .part = finish.part,
                  .axle = axleOrPlaceOnPane});
}

void CarSurfaces::addGrid(const CarFinish& finish,
                          int along,
                          int across,
                          const Vec3& outwards,
                          const Surface& surface,
                          const NormalAt& normalAt)
{
    const auto shareOf = [](int index, int count)
    { return (float) index / (float) count; };

    auto facing = 0.f;

    for (auto i = 0; i < along; ++i)
        for (auto j = 0; j < across; ++j)
            facing += dot(slopeNormal(surface,
                                      ((float) i + 0.5f) / (float) along,
                                      ((float) j + 0.5f) / (float) across),
                          outwards);

    const auto isGlass = finish.part == CarPart::Glass;
    const auto isRearGlass = isGlass && surface(0.5f, 0.5f).z > rearCarGlassStart;
    const auto glassTint = isRearGlass ? rearGlassTint
                           : isGlass   ? frontCarGlassTint
                                       : 1.f;

    const auto isTurned = facing < 0.f;
    const auto first = (std::uint32_t) vertexCount();

    for (auto i = 0; i <= along; ++i)
    {
        const auto u = shareOf(isTurned ? along - i : i, along);

        for (auto j = 0; j <= across; ++j)
        {
            const auto v = shareOf(j, across);
            const auto position = surface(u, v);
            const auto slope = slopeNormal(surface, u, v) * (isTurned ? -1.f : 1.f);
            auto normal = unitOr(slope, outwards);

            if (normalAt)
            {
                normal = normalize(normalAt(position));

                if (dot(normal, outwards) < 0.f)
                    normal = normal * -1.f;
            }

            addVertex(finish,
                      position,
                      normal,
                      glassTint,
                      isGlass ? Vec3 {u, v, 0.f} : axle);
        }
    }

    if (wantedIndices == Indices::Skipped)
        return;

    const auto rowLength = (std::uint32_t) across + 1;

    for (auto i = 0u; i < (std::uint32_t) along; ++i)
    {
        for (auto j = 0u; j < (std::uint32_t) across; ++j)
        {
            const auto a = first + i * rowLength + j;
            const auto b = a + rowLength;
            indices.add({a, b, b + 1, a, b + 1, a + 1});
        }
    }
}

void CarSurfaces::addBox(const CarFinish& finish,
                         const Vec3& middle,
                         const Vec3& size)
{
    const auto right = Vec3 {0.5f * size.x, 0.f, 0.f};
    const auto up = Vec3 {0.f, 0.5f * size.y, 0.f};
    const auto back = Vec3 {0.f, 0.f, 0.5f * size.z};

    const auto addFace =
        [&](const Vec3& outwards, const Vec3& first, const Vec3& second)
    {
        addGrid(finish,
                1,
                1,
                outwards,
                [&](float u, float v)
                {
                    return middle + outwards + first * (2.f * u - 1.f)
                           + second * (2.f * v - 1.f);
                });
    };

    for (auto side: {-1.f, 1.f})
    {
        addFace(right * side, up, back);
        addFace(up * side, right, back);
        addFace(back * side, right, up);
    }
}
} // namespace blendiny::Render
