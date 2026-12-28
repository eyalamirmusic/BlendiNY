#include "GroundPatterns.h"

#include "GroundNoise.h"

namespace blendiny::Render
{
using namespace eacp::GPU;
using EACPModels::Blocks::ComposedProgram;

namespace
{
constexpr auto flagsSize = 1.524f;
constexpr auto landSlabSize = 3.048f;

// Kerb stones repeat after this length, with two joints in it.
constexpr auto kerbCourse = 5.4864f;
constexpr auto kerbTopWidth = 0.164f;

// Each pattern is divided by its own average over the noise, joints included.
constexpr auto meanAsphalt = 0.9966f;
constexpr auto meanFlags = 0.975f;
constexpr auto meanLand = 1.003f;
constexpr auto meanGrass = 1.0355f;
constexpr auto meanKerb = 0.9504f;
constexpr auto meanOther = 0.9957f;

// The average of GroundNoiseTaps::damp up close. From afar the noise is even, and
// even noise is dry.
constexpr auto meanDamp = 0.064f;

// Turned to the street grid.
Float2 onStreetGrid(const Float3& world)
{
    constexpr auto cosine = 0.998027f;
    constexpr auto sine = 0.062791f;

    return float2(world.x() * cosine - world.z() * sine,
                  world.x() * sine + world.z() * cosine);
}

Float4 noiseAt(const Texture2D& noise, const Float2& texel, const Float& level)
{
    return sampleLevel(noise, texel / (float) groundNoiseSize, level);
}

struct GroundNoiseTaps
{
    GroundNoiseTaps(const Texture2D& noise, const Float2& place, const Float& pixel)
        : large(tapAt(noise, place, pixel, 0.119f))
        , wear(tapAt(noise, place, pixel, 0.578f, 13.f))
        , grain(tapAt(noise, place, pixel, 2.17f))
        , chips(tapAt(noise, place, pixel, 27.f))
        , grit(tapAt(noise, place, pixel, 131.f))
        , damp(smoothstep(0.56f,
                          0.804f,
                          0.37f * wear.z() + 0.28f * grain.x() + 0.28f * large.y()
                              + 0.07f * chips.x())
               + meanDamp * smoothstep(0.2f, 1.f, pixel))
        , patina(0.844f + 0.178f * large.x() + 0.094f * wear.y()
                 + 0.055f * grain.z())
    {
    }

    static Float4 tapAt(const Texture2D& noise,
                        const Float2& place,
                        const Float& pixel,
                        float texelsPerMetre,
                        float offset = 0.f)
    {
        // `pixel` is about half a pixel wide.
        auto level = max(log2(pixel * (2.f * texelsPerMetre)), 0.f);
        return noiseAt(noise, place * texelsPerMetre + offset, level);
    }

    Float4 large;
    Float4 wear;
    Float4 grain;
    Float4 chips;
    Float4 grit;
    Float damp;
    Float patina;
};

// A line that keeps its average darkness when it is thinner than a pixel.
Float lineAt(const Float& distance, float halfWidth, const Float& pixel)
{
    auto edge = smoothstep(max(halfWidth - pixel, 0.f), halfWidth + pixel, distance);
    return (1.f - edge) * min(halfWidth / pixel, 1.f);
}

// The even noise that stands for all slabs once they are too small to tell apart.
Float4 slabNoiseAt(const Texture2D& noise,
                   const Float2& slab,
                   const Float& pixel,
                   float slabSize)
{
    auto fade = smoothstep(0.094f * slabSize, 0.286f * slabSize, pixel);
    auto ownTexel = (slab + 0.5f) / (float) groundNoiseSize;
    return 0.5f + (sampleLevel(noise, ownTexel, 0.f) - 0.5f) * (1.f - fade);
}

Float3 tintBetween(const Vec3& cool, const Vec3& warm, const Float& amount)
{
    return float3(cool.x + (warm.x - cool.x) * amount,
                  cool.y + (warm.y - cool.y) * amount,
                  cool.z + (warm.z - cool.z) * amount);
}

struct SlabJoints
{
    SlabJoints(const Float2& distances, const Float2& pixelsToUse)
        : toJoint(distances)
        , pixels(pixelsToUse)
    {
    }

    Float darkness(float halfWidth) const
    {
        return max(lineAt(toJoint.x(), halfWidth, pixels.x()),
                   lineAt(toJoint.y(), halfWidth, pixels.y()));
    }

    Float2 toJoint;
    Float2 pixels;
};

Float3 flagsPattern(const Texture2D& noise,
                    const GroundNoiseTaps& taps,
                    const Float2& place,
                    const Float2& pixels,
                    const Float& pixel)
{
    auto at = place / flagsSize;
    auto within = fract(at) - 0.5f;
    auto joints = SlabJoints {(0.5f - abs(within)) * flagsSize, pixels};
    auto slab = slabNoiseAt(noise, floor(at), pixel, flagsSize);

    auto tint =
        tintBetween({0.965f, 0.981f, 1.019f}, {1.073f, 1.026f, 0.944f}, slab.w());
    auto shade = (0.753f + 0.344f * slab.x() + 0.146f * slab.z()) * taps.patina
                 * (1.f - 0.319f * taps.damp);
    auto jointShade =
        1.f - 0.566f * joints.darkness(0.008f) - 0.218f * joints.darkness(0.018f);

    return tint * (shade * jointShade / meanFlags);
}

Float3 landPattern(const Texture2D& noise,
                   const GroundNoiseTaps& taps,
                   const Float2& place,
                   const Float2& pixels,
                   const Float& pixel)
{
    auto at = place / landSlabSize;
    auto within = fract(at) - 0.5f;
    auto joints = SlabJoints {abs(within) * landSlabSize, pixels};
    auto slab = slabNoiseAt(noise, floor(at + 0.5f), pixel, landSlabSize);

    auto tint =
        tintBetween({0.939f, 0.967f, 1.041f}, {1.074f, 1.041f, 0.951f}, slab.y());
    auto spent = 0.788f + 0.149f * taps.large.z() + 0.189f * taps.wear.x()
                 + 0.112f * taps.grain.w();
    auto jointShade =
        1.f - 0.553f * joints.darkness(0.011f) - 0.113f * joints.darkness(0.101f);

    return tint * (spent * (0.911f + 0.181f * slab.z()) * jointShade / meanLand);
}

Float asphaltPattern(const GroundNoiseTaps& taps)
{
    auto grains =
        1.f + 0.246f * (taps.grit.z() - 0.5f) + 0.172f * (taps.chips.w() - 0.5f);

    return taps.patina * (1.f - 0.176f * taps.damp) * grains / meanAsphalt;
}

Float grassPattern(const GroundNoiseTaps& taps)
{
    return (0.81f + 0.22f * taps.large.w() + 0.11f * taps.wear.y()
            + 0.121f * taps.grain.x())
           / meanGrass;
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

    return taps.patina * stone * (1.f - 0.617f * lineAt(toJoint, 0.0054f, pixel))
           / meanKerb;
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
}

Float GroundPatterns::liesOnGround(const Float& code)
{
    return select(isBetween(codeFromAlpha(code),
                            GroundCover::KerbTopAlongX,
                            GroundCover::GutterAtFarSide),
                  1.f,
                  0.f);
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

Float3 GroundPatterns::laidOver(ComposedProgram& program,
                                const Float3& albedo,
                                const Float& alpha,
                                const Float3& place,
                                const Float3& fromEye,
                                const Float3& unitNormal) const
{
    constexpr auto smallestPixel = 0.0005f;

    auto gridFromEye = onStreetGrid(fromEye);
    auto footprint = program.var(max(
        (abs(dfdx(gridFromEye)) + abs(dfdy(gridFromEye))) * 0.52f, smallestPixel));
    auto patterned = program.var(albedo);
    auto code = codeFromAlpha(alpha);

    auto isPlain =
        isCover(code, GroundCover::None) || isCover(code, GroundCover::Water);

    auto addPattern = [&]
    {
        auto grid = onStreetGrid(place);
        auto pixels = footprint.get();
        auto pixel = max(pixels.x(), pixels.y());
        auto taps = GroundNoiseTaps {noise, grid, pixel};

        auto isKerbTop =
            isBetween(code, GroundCover::KerbTopAlongX, GroundCover::KerbTopAlongZ);
        auto isFlags = isCover(code, GroundCover::Flags);
        auto isLand = isCover(code, GroundCover::Land);
        auto isKerbFace = isCover(code, GroundCover::Curb);
        auto isGrass =
            isCover(code, GroundCover::Park) || isCover(code, GroundCover::Turf);
        auto isGutter =
            isBetween(code, GroundCover::GutterAtKerb, GroundCover::GutterAtFarSide);
        auto isAsphalt = isCover(code, GroundCover::Asphalt) || isGutter;

        auto even = select(isGrass, grassPattern(taps), otherPattern(taps));
        patterned = albedo * select(isAsphalt, asphaltPattern(taps), even);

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

        program.ifThen(
            isFlags || isKerbTop,
            [&]
            {
                patterned = albedo * flagsPattern(noise, taps, grid, pixels, pixel);
            });

        program.ifThen(
            isLand,
            [&]
            { patterned = albedo * landPattern(noise, taps, grid, pixels, pixel); });

        program.ifThen(
            isKerbTop || isKerbFace,
            [&]
            {
                auto facing = abs(onStreetGrid(unitNormal));
                auto runsAlongX = isCover(code, GroundCover::KerbTopAlongX)
                                  || (isKerbFace && facing.y() > facing.x());
                auto granite = albedo * kerbPattern(taps, grid, pixels, runsAlongX);
                auto top = mix(flagsToGranite(granite),
                               patterned.get(),
                               smoothstep(0.3f * kerbTopWidth, kerbTopWidth, pixel));
                patterned = select(isKerbTop, top, granite);
            });
    };

    program.ifThen(!isPlain, addPattern);
    return patterned.get();
}
} // namespace blendiny::Render
