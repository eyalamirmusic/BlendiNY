#include "GroundPatterns.h"

#include "GroundNoise.h"
#include "SidewalkStains.h"
#include "SohoStone.h"
#include "VertexDecoding.h"

namespace blendiny::Render
{
using namespace eacp::GPU;
using EACPModels::Blocks::ComposedProgram;

namespace
{
constexpr auto landSlabSize = 3.048f;

// Kerb stones repeat after this length, with two joints in it.
constexpr auto kerbCourse = 5.4864f;
constexpr auto kerbTopWidth = 0.164f;

// Each pattern is divided by its own average over the noise, joints included.
constexpr auto meanFlags = 0.971f;
constexpr auto meanLand = 1.003f;
constexpr auto meanGrass = Vec3 {0.5558f, 1.2289f, 0.7819f};
constexpr auto meanKerb = 0.9504f;
constexpr auto meanOther = 0.9957f;

constexpr auto gridCosine = 0.998027f;
constexpr auto gridSine = 0.062791f;

// Turned to the street grid.
Float2 onStreetGrid(const Float3& world)
{
    return float2(world.x() * gridCosine - world.z() * gridSine,
                  world.x() * gridSine + world.z() * gridCosine);
}

// Back to the world's x and z.
Float2 offStreetGrid(const Float2& grid)
{
    return float2(grid.x() * gridCosine + grid.y() * gridSine,
                  grid.y() * gridCosine - grid.x() * gridSine);
}

// The even noise that stands for all slabs once they are too small to tell apart.
Float4 fadedSlabNoise(const Float4& seed, const Float& pixel, float slabSize)
{
    auto fade = smoothstep(0.094f * slabSize, 0.286f * slabSize, pixel);
    return 0.5f + (seed - 0.5f) * (1.f - fade);
}

Float3 tintBetween(const Vec3& cool, const Vec3& warm, const Float& amount)
{
    return float3(cool.x + (warm.x - cool.x) * amount,
                  cool.y + (warm.y - cool.y) * amount,
                  cool.z + (warm.z - cool.z) * amount);
}

struct StainedFlags
{
    Float3 colour;
    Float smoothness;
};

StainedFlags stainedFlags(const Float3& albedo,
                          const Texture2D& noise,
                          const GroundScans& scans,
                          const GroundNoiseTaps& taps,
                          const ScannedPlace& place,
                          const Float2& pixels,
                          const Float& pixel)
{
    auto at = place.grid / flagsSize;
    auto within = fract(at) - 0.5f;
    auto joints = SlabJoints {(0.5f - abs(within)) * flagsSize, pixels};
    auto seed = groundCellNoise(noise, floor(at));
    auto slab = fadedSlabNoise(seed, pixel, flagsSize);
    auto stains = SidewalkStains {noise, taps, place, slab, joints};

    auto tint =
        tintBetween({0.965f, 0.981f, 1.019f}, {1.073f, 1.026f, 0.944f}, slab.w());
    auto shade = (0.753f + 0.344f * slab.x() + 0.146f * slab.z()) * taps.patina
                 * (1.f - 0.319f * taps.damp);
    auto jointShade = 1.f - 0.566f * joints.darkness(0.008f)
                      - 0.218f * joints.darkness(0.018f) - 0.189f * stains.dampEdge;
    auto factor = scans.flags(place, seed) * tint
                  * (shade * jointShade * stains.wornShade / meanFlags);

    return {stains.withGum(albedo * factor), stains.smoothness()};
}

Float3 landPattern(const Texture2D& noise,
                   const GroundScans& scans,
                   const GroundNoiseTaps& taps,
                   const ScannedPlace& place,
                   const Float2& pixels,
                   const Float& pixel)
{
    auto at = place.grid / landSlabSize;
    auto within = fract(at) - 0.5f;
    auto joints = SlabJoints {abs(within) * landSlabSize, pixels};
    auto slab = fadedSlabNoise(
        groundCellNoise(noise, floor(at + 0.5f)), pixel, landSlabSize);

    auto tint =
        tintBetween({0.939f, 0.967f, 1.041f}, {1.074f, 1.041f, 0.951f}, slab.y());
    auto spent = 0.788f + 0.149f * taps.large.z() + 0.189f * taps.wear.x()
                 + 0.112f * taps.grain.w();
    auto jointShade =
        1.f - 0.553f * joints.darkness(0.011f) - 0.113f * joints.darkness(0.101f);

    return scans.land(place) * tint
           * (spent * (0.911f + 0.181f * slab.z()) * jointShade / meanLand);
}

Float3 asphaltStones(const GroundScans& scans,
                     const GroundNoiseTaps& taps,
                     const ScannedPlace& place)
{
    auto turnedShare = 0.103f + 0.319f * taps.large.w();
    auto speckle =
        0.078f * (taps.grit.z() - 0.5f) + 0.043f * (taps.chips.z() - 0.5f);

    return scans.asphalt(place, turnedShare, speckle);
}

Float3 grassPattern(const GroundScans& scans,
                    const GroundNoiseTaps& taps,
                    const ScannedPlace& place)
{
    auto hue = tintBetween({0.465f, 1.20f, 0.76f},
                           {0.894f, 1.12f, 0.73f},
                           smoothstep(0.51f, 0.93f, taps.large.z()));
    auto shade = 0.81f + 0.22f * taps.large.w() + 0.11f * taps.wear.y()
                 + 0.121f * taps.grain.x();
    auto lit = scans.grass(place, 0.12f + 0.42f * taps.wear.w()) * hue * shade;

    return float3(
        lit.x() / meanGrass.x, lit.y() / meanGrass.y, lit.z() / meanGrass.z);
}

// Turf is a mix of park grass and one even green.
Float3 turfPattern(const Float3& grass)
{
    constexpr auto grassShare = Vec3 {0.6554f, 0.5829f, 0.5514f};

    return float3((grass.x() - 1.f) * grassShare.x + 1.f,
                  (grass.y() - 1.f) * grassShare.y + 1.f,
                  (grass.z() - 1.f) * grassShare.z + 1.f);
}

Float2 grassTilt(const GroundScans& scans,
                 const GroundNoiseTaps& taps,
                 const ScannedPlace& place)
{
    auto fromNoise = (taps.grit.zw() - 0.5f) * 0.128f
                     + (float2(taps.chips.y(), taps.chips.w()) - 0.5f) * 0.063f
                     + (taps.grain.xy() - 0.5f) * 0.036f
                     + (float2(taps.chips.x(), taps.chips.z()) - 0.5f) * 0.17f;

    return scans.grassTilt(place) + fromNoise * reliefShareOf(place);
}

Float otherPattern(const GroundNoiseTaps& taps)
{
    return taps.patina * (1.f - 0.19f * taps.damp) / meanOther;
}

Float kerbPattern(const GroundNoiseTaps& taps,
                  const Float2& place,
                  const Float2& pixels,
                  const Bool& runsAlongX)
{
    auto along = select(runsAlongX, place.x() + 0.281f, place.y() + 1.192f);
    auto secondJoint = select(runsAlongX, 2.432f, 3.032f);
    auto pixel = select(runsAlongX, pixels.x(), pixels.y());

    auto intoCourse = fract(along / kerbCourse) * kerbCourse;
    auto toJoint =
        min(min(intoCourse, kerbCourse - intoCourse), abs(intoCourse - secondJoint));
    auto stone = 0.633f + 0.466f * taps.grain.z() + 0.177f * taps.chips.x()
                 - 0.215f * taps.damp;

    return taps.patina * stone
           * (1.f - 0.617f * groundLineAt(toJoint, 0.0054f, pixel)) / meanKerb;
}

Float3 tilted(const Float3& unitNormal, const Float2& onGrid)
{
    auto tilt = offStreetGrid(onGrid);

    return normalize(unitNormal + float3(tilt.x(), onGrid.x() * 0.f, tilt.y()));
}

// From the colour of a sidewalk to that of its granite edge.
Float3 flagsToGranite(const Float3& flags)
{
    return float3(flags.x() * 0.794f, flags.y() * 0.817f, flags.z() * 0.867f);
}

Bool isCover(const Float& code, GroundCover cover)
{
    return abs(code - (float) cover) < 0.5f;
}

Bool isBetween(const Float& code, GroundCover first, GroundCover last)
{
    return code > (float) first - 0.5f && code < (float) last + 0.5f;
}

Float codeFromAlpha(const Float& alpha)
{
    return alpha * 255.f;
}
} // namespace

GroundPatterns::GroundPatterns()
    : noiseTexture(makeGroundNoise())
{
    noise.sampling = {TextureFilter::Linear, TextureAddressMode::Repeat};
    noise = noiseTexture;
}

void GroundPatterns::visit(ShaderVisitor& visitor)
{
    visitor("groundNoise", noise);
    scans.visit(visitor);
}

void GroundPatterns::visitWithoutSamplers(ShaderVisitor& visitor)
{
    scans.visitWithoutSamplers(visitor);
    roadWear.visit(visitor);
}

Float GroundPatterns::liesOnGround(const Float& code)
{
    auto cover = codeFromAlpha(code);
    auto isStrip =
        isBetween(cover, GroundCover::KerbTopAlongX, GroundCover::GutterAtFarSide);
    auto isSlab =
        isBetween(cover, GroundCover::SohoGranite, GroundCover::SohoKerbStone);
    auto isKerbFace = isCover(cover, GroundCover::SohoKerbFace);
    return select(isStrip || isSlab || isKerbFace, 1.f, 0.f);
}

Float3 GroundPatterns::normalFrom(const Float2& packedNormal, const Float& alpha)
{
    auto code = codeFromAlpha(alpha);
    auto isSlab =
        isBetween(code, GroundCover::SohoGranite, GroundCover::SohoKerbStone);
    auto level = packedNormal.x() * 0.f;
    auto unpacked = select(isSlab,
                           float3(level, level + 1.f, level),
                           normalFromOctahedral(packedNormal));

    return select(isCover(code, GroundCover::SohoKerbFace),
                  kerbFaceNormal(packedNormal),
                  unpacked);
}

Float2 GroundPatterns::onSlabFrom(const Float2& packedNormal, const Float& alpha)
{
    return placeOnSlab(packedNormal,
                       isCover(codeFromAlpha(alpha), GroundCover::SohoKerbFace));
}

Float2 GroundPatterns::roughnessAndHighlight(const Float& alpha)
{
    auto code = codeFromAlpha(alpha);
    auto isGrass =
        isCover(code, GroundCover::Park) || isCover(code, GroundCover::Turf);
    auto isStone = isCover(code, GroundCover::Stone)
                   || isBetween(code, GroundCover::Curb, GroundCover::KerbTopAlongZ);

    auto paved = select(
        isStone, roughnessOf(GroundCover::Stone), roughnessOf(GroundCover::Asphalt));
    auto ground = select(isGrass, roughnessOf(GroundCover::Park), paved);
    auto roughness = select(
        isCover(code, GroundCover::None), roughnessOf(GroundCover::None), ground);

    return float2(roughness, select(isCover(code, GroundCover::Water), 0.f, 1.f));
}

GroundFinish GroundPatterns::laidOver(ComposedProgram& program,
                                      const GroundFinish& ground,
                                      const Float& alpha,
                                      const Float3& place,
                                      const Float3& fromEye,
                                      const Float2& onSlab) const
{
    constexpr auto smallestPixel = 0.0005f;

    auto slabStepRight = program.var(dfdx(onSlab));
    auto slabStepDown = program.var(dfdy(onSlab));

    auto gridFromEye = onStreetGrid(fromEye);
    auto stepRight = program.var(dfdx(gridFromEye));
    auto stepDown = program.var(dfdy(gridFromEye));
    auto footprint = program.var(
        max((abs(stepRight.get()) + abs(stepDown.get())) * 0.52f, smallestPixel));
    auto albedo = ground.albedo;
    auto patterned = program.var(albedo);
    auto unitNormal = program.var(ground.unitNormal);
    auto roughness = program.var(ground.roughness);
    auto metalness = program.var(ground.metalness);
    auto code = codeFromAlpha(alpha);

    // Folds the upright face of a kerb out, or it would show stripes.
    auto climbRight = program.var(dfdx(fromEye.y()));
    auto climbDown = program.var(dfdy(fromEye.y()));
    auto isUpright =
        isCover(code, GroundCover::Curb) || isCover(code, GroundCover::SohoKerbFace);
    auto unrolled = onStreetGrid(ground.unitNormal) * select(isUpright, 1.f, 0.f);

    auto isPlain =
        isCover(code, GroundCover::None) || isCover(code, GroundCover::Water);

    auto addPattern = [&]
    {
        auto grid = onStreetGrid(place);
        auto pixels = footprint.get();
        auto pixel = max(pixels.x(), pixels.y());
        auto taps = GroundNoiseTaps {noise, grid, pixel};
        auto scanned = ScannedPlace {grid + unrolled * place.y(),
                                     stepRight.get() + unrolled * climbRight.get(),
                                     stepDown.get() + unrolled * climbDown.get()};

        auto isKerbTop =
            isBetween(code, GroundCover::KerbTopAlongX, GroundCover::KerbTopAlongZ);
        auto isFlags = isCover(code, GroundCover::Flags);
        auto isLand = isCover(code, GroundCover::Land);
        auto isKerbFace = isCover(code, GroundCover::Curb);
        auto isTurf = isCover(code, GroundCover::Turf);
        auto isGrass = isCover(code, GroundCover::Park) || isTurf;
        auto isGutter =
            isBetween(code, GroundCover::GutterAtKerb, GroundCover::GutterAtFarSide);
        auto isAsphalt = isCover(code, GroundCover::Asphalt) || isGutter;

        patterned = albedo * otherPattern(taps);

        program.ifThen(isGrass,
                       [&]
                       {
                           auto grass = grassPattern(scans, taps, scanned);
                           patterned =
                               albedo * select(isTurf, turfPattern(grass), grass);
                           unitNormal = tilted(ground.unitNormal,
                                               grassTilt(scans, taps, scanned));
                       });

        program.ifThen(isAsphalt,
                       [&]
                       {
                           auto worn = roadWear.wornAsphalt(
                               program,
                               noise,
                               scans.sampler(),
                               taps,
                               scanned,
                               float2(place.x(), place.z()),
                               asphaltStones(scans, taps, scanned));

                           patterned = albedo * worn.factor;
                           roughness = worn.roughness;
                           metalness = worn.metalness;
                           unitNormal =
                               tilted(ground.unitNormal,
                                      scans.asphaltTilt(scanned) * worn.reliefShare
                                          + worn.tilt);
                       });

        program.ifThen(
            isGutter,
            [&]
            {
                auto fromKerb = (code - (float) GroundCover::GutterAtKerb)
                                * (gutterWidth / 100.f);
                auto dirt = 1.f - smoothstep(0.033f, gutterWidth, fromKerb);
                auto wideEnough = 1.f - smoothstep(0.1f, gutterWidth, pixel);
                patterned = patterned.get() * (1.f - 0.25f * dirt * wideEnough);
            });

        program.ifThen(isFlags || isKerbTop,
                       [&]
                       {
                           auto flags = stainedFlags(
                               albedo, noise, scans, taps, scanned, pixels, pixel);
                           patterned = flags.colour;
                           roughness = ground.roughness
                                       - select(isFlags, flags.smoothness, 0.f);
                       });

        program.ifThen(
            isLand,
            [&]
            {
                patterned =
                    albedo * landPattern(noise, scans, taps, scanned, pixels, pixel);
            });

        program.ifThen(
            isBetween(code, GroundCover::SohoKerbFace, GroundCover::SohoKerbStone),
            [&]
            {
                auto slabs = sohoStoneOver(
                    ground,
                    noise,
                    scans,
                    {float2(place.x(), place.z())
                         + offStreetGrid(unrolled) * place.y(),
                     offStreetGrid(scanned.stepRight),
                     offStreetGrid(scanned.stepDown)},
                    {code, onSlab, slabStepRight.get(), slabStepDown.get()});

                patterned = slabs.albedo;
                unitNormal = slabs.unitNormal;
                roughness = slabs.roughness;
            });

        program.ifThen(
            isKerbTop || isKerbFace,
            [&]
            {
                auto facing = abs(onStreetGrid(ground.unitNormal));
                auto runsAlongX = isCover(code, GroundCover::KerbTopAlongX)
                                  || (isKerbFace && facing.y() > facing.x());
                auto granite = albedo * scans.kerb(scanned)
                               * kerbPattern(taps, grid, pixels, runsAlongX);
                auto top = mix(flagsToGranite(granite),
                               patterned.get(),
                               smoothstep(0.3f * kerbTopWidth, kerbTopWidth, pixel));
                patterned = select(isKerbTop, top, granite);
            });
    };

    program.ifThen(!isPlain, addPattern);
    return {patterned.get(), unitNormal.get(), roughness.get(), metalness.get()};
}
} // namespace blendiny::Render
