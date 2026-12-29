// Ported from parts/street.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
#include "SohoStone.h"

#include "SlabJoints.h"

#include <cmath>

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
constexpr auto graniteTints =
    std::array {0xfff8eeu, 0xddd9d5u, 0xf6efe8u, 0xe3dacfu};
constexpr auto bluestoneTints = std::array {0xb8bbc3u, 0xbebfc1u, 0x999fabu};
constexpr auto cementTints = std::array {0xffffffu, 0xf9f8f5u, 0xfaf5f0u};
constexpr auto kerbStoneTints = std::array {0xc7c4beu, 0xa9adaeu, 0xcccac0u};

// Metres. Two rows of slabs lie between the kerb stones and the buildings.
constexpr auto kerbStoneWidth = 0.23f;
constexpr auto fromKerbToMiddleJoint = 1.85f;

// The octahedral normals of a slab's corners: this far from the middle of its upper
// half, where they stay valid and point up.
constexpr auto cornerReach = 0.25f;
constexpr auto cornerMiddle = 0.75f;

// The octahedral normals of a kerb face's ends point roughly the way it faces, and the
// sign of the part along the face tells its ends apart.
constexpr auto kerbFaceOutward = 0.75f;
constexpr auto kerbFaceAlong = 0.25f;

SNorm16x2 packedKerbFaceEnd(const Vec3& outward, const Vec3& towardsEnd)
{
    auto packed =
        SNorm16x2::from(outward.x * kerbFaceOutward, towardsEnd.z * kerbFaceAlong);

    if (outward.z > 0.5f)
        packed = SNorm16x2::from(towardsEnd.x * kerbFaceAlong, 0.f);
    else if (outward.z < -0.5f)
        packed = SNorm16x2::from(towardsEnd.x * kerbFaceOutward, 1.f);

    return packed;
}

Bool facesNorth(const Float2& packedNormal)
{
    return packedNormal.y() > 0.5f;
}

Bool facesAlongZ(const Float2& packedNormal)
{
    return facesNorth(packedNormal) || abs(packedNormal.x()) < 0.5f;
}

// Each side of the middle of a joint.
constexpr auto gapHalfWidth = 0.004f;
constexpr auto bevelHalfWidth = 0.0075f;
constexpr auto bevelHeight = 0.03f;

// The dark line where the kerb stones meet the slabs falls to 1/e this far away.
constexpr auto creaseReach = 1.f / 85.f;

Float2 pixelsOn(const ScannedPlace& place)
{
    constexpr auto smallestPixel = 0.0005f;
    return max((abs(place.stepRight) + abs(place.stepDown)) * 0.52f, smallestPixel);
}

template <typename Roads>
Float distanceToRoad(const Float& position, const Roads& roads)
{
    auto distanceTo = [&](const SohoRoad& road)
    { return abs(position - road.centre) - road.halfWidth; };

    auto nearest = distanceTo(roads.front());

    for (auto& road: roads)
        nearest = min(nearest, distanceTo(road));

    return nearest;
}

struct PlaceOnSidewalk
{
    PlaceOnSidewalk(const Float2& place,
                    const Float2& pixels,
                    const Bool& isKerbFace)
        : toNorthSouthRoad(distanceToRoad(place.x(), sohoNorthSouthRoads))
        , toEastWestRoad(distanceToRoad(place.y(), sohoEastWestRoads))
        , runsAlongZ(toNorthSouthRoad < toEastWestRoad)
        , fromKerb(select(isKerbFace, 0.f, min(toNorthSouthRoad, toEastWestRoad)))
        , pixelAcross(
              select(isKerbFace, 0.f, select(runsAlongZ, pixels.x(), pixels.y())))
    {
    }

    // Moves to the clean middle of the sidewalk before a pixel is as wide as the stains.
    Float fromKerbForStains() const
    {
        auto isFar = smoothstep(0.25f, 0.8f, pixelAcross);
        return mix(fromKerb, fromKerb * 0.f + fromKerbToMiddleJoint, isFar);
    }

    Float toNorthSouthRoad;
    Float toEastWestRoad;
    Bool runsAlongZ;
    Float fromKerb;
    Float pixelAcross;
};

SlabJoints jointsAround(const SlabPart& slab,
                        const ScannedPlace& place,
                        const Float2& pixels)
{
    constexpr auto smallestStep = 0.000001f;

    auto metres = abs(place.stepRight) + abs(place.stepDown);
    auto shares = max(abs(slab.stepRight) + abs(slab.stepDown), smallestStep);
    auto halfSize = metres / shares;

    return {abs(1.f - abs(slab.place)) * halfSize, pixels};
}

float linearFromSrgbByte(std::uint32_t encoded)
{
    auto channel = (float) encoded / 255.f;
    return channel <= 0.04045f ? channel / 12.92f
                               : std::pow((channel + 0.055f) / 1.055f, 2.4f);
}

Vec3 averageOf(std::span<const std::uint32_t> tints)
{
    auto sum = Vec3 {};

    for (auto tint: tints)
        sum = sum
              + Vec3 {linearFromSrgbByte(tint >> 16 & 0xffu),
                      linearFromSrgbByte(tint >> 8 & 0xffu),
                      linearFromSrgbByte(tint & 0xffu)};

    return sum * (1.f / (float) tints.size());
}

// The average of the slabs around, once they are too small to tell apart.
Float3 calmTint(const Float3& tint,
                const Float& code,
                const Float& pixel,
                const Float& pixelAcross)
{
    auto is = [&](GroundCover cover) { return abs(code - (float) cover) < 0.5f; };
    auto average = [&](GroundCover cover)
    {
        auto [red, green, blue] = averageOf(sohoTintsOf(cover));
        auto nothing = code * 0.f;
        return float3(nothing + red, nothing + green, nothing + blue);
    };

    auto isKerb = is(GroundCover::SohoKerbStone);
    auto paved = select(is(GroundCover::SohoCement),
                        average(GroundCover::SohoCement),
                        average(GroundCover::SohoGranite));
    auto flat = select(
        is(GroundCover::SohoBluestone), average(GroundCover::SohoBluestone), paved);
    auto around = select(
        is(GroundCover::SohoKerbFace), average(GroundCover::SohoKerbStone), flat);
    auto kerbIsNarrow =
        smoothstep(0.3f * kerbStoneWidth, kerbStoneWidth, pixelAcross);
    auto slabIsSmall = smoothstep(0.3f, 1.f, pixel);

    return mix(tint, around, select(isKerb, kerbIsNarrow, slabIsSmall));
}
} // namespace

std::span<const std::uint32_t> sohoTintsOf(GroundCover stone)
{
    auto tints = std::span<const std::uint32_t> {graniteTints};

    if (stone == GroundCover::SohoBluestone)
        tints = bluestoneTints;
    else if (stone == GroundCover::SohoCement)
        tints = cementTints;
    else if (stone == GroundCover::SohoKerbStone)
        tints = kerbStoneTints;

    return tints;
}

void addSohoSlab(Mesh& mesh, const SohoSlabShape& slab)
{
    auto tint = Color::fromRGB(sohoTintsOf(slab.stone)[(std::size_t) slab.tint]);
    auto [red, green, blue, alpha] = covered(tint, slab.stone);
    auto colour = UNorm8x4::fromFloats(red, green, blue, alpha);

    auto addCorner = [&](const Vec3& position, float eastward, float southward)
    {
        auto index = (std::uint32_t) mesh.vertices.size();
        auto corner = SNorm16x2::from(eastward * cornerReach,
                                      cornerMiddle + southward * cornerReach);
        mesh.vertices.add({position, corner, colour});
        mesh.bounds.include(position);
        return index;
    };

    auto& [west, height, north] = slab.northWest;
    auto& [east, sameHeight, south] = slab.southEast;

    auto northWest = addCorner({west, height, north}, -1.f, -1.f);
    auto southWest = addCorner({west, height, south}, -1.f, 1.f);
    auto southEast = addCorner({east, sameHeight, south}, 1.f, 1.f);
    auto northEast = addCorner({east, sameHeight, north}, 1.f, -1.f);

    mesh.addTriangle(northWest, southWest, southEast);
    mesh.addTriangle(northWest, southEast, northEast);
}

void addSohoKerbFace(Mesh& mesh, const SohoKerbFaceShape& face)
{
    auto tint = Color::fromRGB(sohoTintsOf(face.stone)[(std::size_t) face.tint]);
    auto [red, green, blue, alpha] = covered(tint, GroundCover::SohoKerbFace);
    auto colour = UNorm8x4::fromFloats(red, green, blue, alpha);

    auto along = normalize(face.topRight - face.topLeft);
    auto outward = Vec3 {-along.z, 0.f, along.x};

    auto addCorner = [&](Vec3 position, float drop, float end)
    {
        auto index = (std::uint32_t) mesh.vertices.size();
        position.y -= drop;
        mesh.vertices.add(
            {position, packedKerbFaceEnd(outward, along * end), colour});
        mesh.bounds.include(position);
        return index;
    };

    auto topLeft = addCorner(face.topLeft, 0.f, -1.f);
    auto bottomLeft = addCorner(face.topLeft, face.height, -1.f);
    auto bottomRight = addCorner(face.topRight, face.height, 1.f);
    auto topRight = addCorner(face.topRight, 0.f, 1.f);

    mesh.addTriangle(topLeft, bottomLeft, bottomRight);
    mesh.addTriangle(topLeft, bottomRight, topRight);
}

Float3 kerbFaceNormal(const Float2& packedNormal)
{
    auto level = packedNormal.x() * 0.f;
    auto alongZ = select(facesNorth(packedNormal), level - 1.f, level + 1.f);

    return select(facesAlongZ(packedNormal),
                  float3(level, level, alongZ),
                  float3(sign(packedNormal.x()), level, level));
}

Float2 placeOnSlab(const Float2& packedNormal, const Bool& isKerbFace)
{
    auto level = packedNormal.x() * 0.f;
    auto onTop = float2(packedNormal.x(), packedNormal.y() - cornerMiddle)
                 * (1.f / cornerReach);
    auto onFace = select(facesAlongZ(packedNormal),
                         float2(sign(packedNormal.x()), level),
                         float2(level, sign(packedNormal.y())));

    return select(isKerbFace, onFace, onTop);
}

GroundFinish sohoStoneOver(const GroundFinish& ground,
                           const Texture2D& noise,
                           const GroundScans& scans,
                           const ScannedPlace& place,
                           const SlabPart& slab)
{
    auto pixels = pixelsOn(place);
    auto pixel = max(pixels.x(), pixels.y());
    auto tapAt = [&](float texelsPerMetre)
    { return GroundNoiseTaps::tapAt(noise, place.grid, pixel, texelsPerMetre); };

    auto macro = tapAt(0.77f);
    auto stain = tapAt(3.54f);
    auto gumNoise = tapAt(29.f);
    auto sand = tapAt(64.f);
    auto speck = tapAt(150.f);

    auto isKerbFace = slab.code < (float) GroundCover::SohoKerbFace + 0.5f;
    auto sidewalk = PlaceOnSidewalk {place.grid, pixels, isKerbFace};
    auto fromKerb = sidewalk.fromKerbForStains();
    auto fromKerbStones = abs(fromKerb - kerbStoneWidth);

    auto stained = smoothstep(
        0.55f, 0.77f, stain.x() * 0.4f + macro.y() * 0.5f + 0.1f * speck.x());
    auto drip = stain.x() * 0.67f + macro.y() * 0.23f + sand.x() * 0.1f;
    auto wet = 1.f
               - smoothstep(0.f - 0.06f - sidewalk.pixelAcross,
                            0.092f + sidewalk.pixelAcross,
                            fromKerb - 0.09f * drip);
    auto weathered = 1.f - smoothstep(0.f, 0.414f, abs(fromKerb - 0.242f));

    auto blurredCrease = creaseReach + sidewalk.pixelAcross;
    auto crease =
        exp((0.f - fromKerbStones) / blurredCrease) * (creaseReach / blurredCrease);

    auto besideWall = 0.637f + 0.363f * smoothstep(0.f, 0.51f, 3.3f - fromKerb);
    auto shade = besideWall
                 * (1.f - 0.25f * wet - 0.19f * crease - 0.34f * stained
                    - 0.141f * weathered * (0.27f + drip))
                 * (0.761f + 0.373f * macro.x() + 0.136f * stain.z());

    auto joints = jointsAround(slab, place, pixels);
    auto hasJoints =
        select(abs(slab.code - (float) GroundCover::SohoStone) > 0.5f, 1.f, 0.f);
    auto top = bevelHeight * (1.f - hasJoints * joints.darkness(bevelHalfWidth));
    auto height = select(isKerbFace, 0.f, top) - 0.018f * (speck.z() - 0.5f);
    auto jointShade = (0.55f + 0.45f * smoothstep(0.f, 0.032f, max(height, 0.f)))
                      * (1.f - 0.7f * hasJoints * joints.darkness(gapHalfWidth));

    auto dirt = (weathered + 0.52f * wet)
                * smoothstep(0.46f,
                             0.81f,
                             0.56f * drip + 0.3f * sand.y() + 0.14f * speck.x());
    auto fromTrodden = abs(fromKerb - 1.256f + 0.14f * (macro.y() - 0.5f));
    auto worn = 1.f - min(dirt * 0.46f, 0.52f)
                - 0.058f * (1.f - smoothstep(0.17f, 0.68f, fromTrodden));

    auto fleck = 1.f - 0.6f * smoothstep(0.9f, 0.98f, sand.y());
    auto gum = smoothstep(0.85f, 0.94f, gumNoise.z() + 0.17f * (speck.x() - 0.5f));
    auto grit = 0.111f * (speck.x() - 0.5f) + 0.044f * (sand.x() - 0.5f);

    auto tint = calmTint(ground.albedo, slab.code, pixel, sidewalk.pixelAcross);
    auto albedo = tint * scans.sohoStone(place)
                      * (shade * jointShade * worn * fleck * (1.f - 0.46f * gum))
                  + grit;

    auto tilt = (speck.xyz() - 0.5f) * 0.095f + (stain.xyz() - 0.5f) * 0.046f
                + (sand.xyz() - 0.5f) * 0.027f;
    auto roughness = 0.79f + 0.085f * (macro.z() - 0.5f) - 0.14f * stained
                     - 0.149f * wet + 0.062f * weathered;

    return {max(albedo, 0.013f),
            normalize(ground.unitNormal + tilt),
            clamp(roughness, 0.45f, 0.9f),
            ground.metalness};
}
} // namespace blendiny::Render
