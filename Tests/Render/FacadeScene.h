#pragma once

#include "Offscreen.h"

#include <blendiny/Render/WallRenderer.h>

#include <array>

namespace RenderTests::Facades
{
using namespace blendiny::Render;

constexpr auto partyWall = std::uint8_t {0};
constexpr auto openSide = std::uint8_t {1};
constexpr auto street = std::uint8_t {2};

// Leaves the bay width of the building's type as it is.
constexpr auto plainSeed = 3u;

inline const auto palette = Color::fromRGB(0xbcbcbc);

inline WallRecord
    streetWall(float width, float rise, int floors, float firstStorey = 0.f)
{
    auto wall = WallRecord {};
    wall.width = width;
    wall.rise = rise;
    wall.floors = (std::uint8_t) floors;
    wall.firstStorey = firstStorey;
    wall.frontage = street;
    return wall;
}

inline BuildingRecord buildingOf(int type, unsigned seed = plainSeed)
{
    auto building = BuildingRecord {};
    building.seed = seed;
    building.type = (std::uint8_t) type;
    building.colour =
        eacp::GPU::UNorm8x4::fromFloats(palette.r, palette.g, palette.b, palette.a);
    return building;
}

// A wall that starts at `from`, and reaches `buried` metres below its first storey.
inline void addWall(WallMesh& mesh,
                    const WallRecord& record,
                    const Vec3& from,
                    const Vec3& normal,
                    float buried = 0.f)
{
    const auto wall = WallIndex {(std::uint32_t) mesh.walls.size()};
    const auto first = (std::uint32_t) mesh.vertices.size();
    const auto direction = cross(upwards, normal);

    auto corner = [&](float along, float up)
    {
        const auto position =
            from + direction * along + upwards * (record.floorY + up);
        mesh.vertices.add({position, along, packedNormal(normal), wall});
        mesh.bounds.include(position);
    };

    corner(0.f, -buried);
    corner(record.width, -buried);
    corner(record.width, record.rise);
    corner(0.f, record.rise);

    mesh.indices.add({first, first + 1, first + 2, first, first + 2, first + 3});
    mesh.walls.add(record);
}

inline WallMesh meshOf(const WallRecord& record,
                       int type,
                       float buried = 0.f,
                       unsigned seed = plainSeed)
{
    auto mesh = WallMesh {};
    mesh.buildings.add(buildingOf(type, seed));
    addWall(mesh, record, {}, south, buried);
    return mesh;
}

// Without perspective, so without fog.
inline Mat4
    viewOf(const Vec3& centre, const Vec3& direction, float width, float height)
{
    constexpr auto distance = 500.f;
    return Mat4::orthographic(-width / 2.f,
                              width / 2.f,
                              -height / 2.f,
                              height / 2.f,
                              1.f,
                              2.f * distance)
           * Mat4::lookAt(centre - direction * distance, centre, upwards);
}

// Without bricks, joints and stains, unless it is given other colours.
struct FacadeView final : eacp::GPU::GPUView
{
    FacadeView(int samples,
               const WallMesh& mesh,
               WallColours colours = WallColours::plain)
        : walls(samples, colours)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});
        walls.add(mesh);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        {
            auto pass = scene.beginPass(frame, {});
            walls.draw(pass, viewProjection);
        }

        scene.present(frame);
    }

    // Shows this rectangle of a wall that starts at the origin and faces south.
    Image imageOf(float centreAlong, float centreUp, float width, float height)
    {
        return imageThrough(
            viewOf({centreAlong, centreUp, 0.f}, north, width, height));
    }

    Image imageThrough(const Mat4& view)
    {
        viewProjection = view;
        auto image = renderToImage(1.f);
        nano::check(image.isValid());
        return image;
    }

    WallRenderer walls;
    SceneTarget scene;
    Mat4 viewProjection;
};

template <typename Visit>
void forEachPixel(const Visit& visit)
{
    for (auto y = 0; y < imageSize; ++y)
        for (auto x = 0; x < imageSize; ++x)
            visit(x, y);
}

// Turns a pixel of a south wall back into its linear albedo, as a share of the
// palette colour's.
struct AlbedoScale
{
    explicit AlbedoScale(OffscreenView& view)
    {
        auto ramp = Mesh {};
        const auto half = 0.5f;
        const auto bottomLeft =
            ramp.addVertex({-half, -half, 0.f}, south, Color::black());
        const auto bottomRight = ramp.addVertex({half, -half, 0.f}, south, palette);
        const auto topRight = ramp.addVertex({half, half, 0.f}, south, palette);
        const auto topLeft =
            ramp.addVertex({-half, half, 0.f}, south, Color::black());
        ramp.addTriangle(bottomLeft, bottomRight, topRight);
        ramp.addTriangle(bottomLeft, topRight, topLeft);

        view.renderer.add(ramp);
        view.viewProjection = viewOf({}, north, 1.f, 1.f);
        const auto image = view.imageNow();

        for (auto x = 0; x < imageSize; ++x)
            shown[(std::size_t) x] = image.at(x, middle).g;

        nano::check(std::ranges::is_sorted(shown));
    }

    // The bright end rises by less than an 8-bit step a pixel, so neighbours can be
    // equal: the middle of such a run is its share.
    float shareOf(const Color& pixel) const
    {
        const auto equals = std::ranges::equal_range(shown, pixel.g);
        const auto numDarker = (float) (equals.begin() - shown.begin());

        if (!equals.empty())
            return (numDarker + (float) equals.size() * 0.5f) / (float) imageSize;

        if (equals.begin() == shown.begin())
            return 0.f;

        if (equals.begin() == shown.end())
            return 1.f;

        const auto low = *std::prev(equals.begin());
        const auto high = *equals.begin();

        return (numDarker - 0.5f + (pixel.g - low) / (high - low))
               / (float) imageSize;
    }

    std::array<float, imageSize> shown {};
};
} // namespace RenderTests::Facades
