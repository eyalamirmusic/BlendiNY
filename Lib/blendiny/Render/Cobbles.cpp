// Ported from parts/street.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
#include "Cobbles.h"

#include "GroundCover.h"
#include "GroundNoise.h"
#include "SohoStone.h"

#include <array>

namespace blendiny::Render
{
using namespace eacp::GPU;
using EACPModels::Blocks::ComposedProgram;

namespace
{
constexpr auto cobbleNoiseSeed = 721858u;

// Along a course and across the courses.
constexpr auto scansPerMetreAlong = 0.244f;
constexpr auto scansPerMetreAcross = 0.596f;
constexpr auto coursesPerScan = 12.f;

// Beside the kerb the stones lie along it.
constexpr auto gutterStonesWidth = 0.286f;

// Metres between the patterns of neighbouring streets.
constexpr auto shiftPerStreet = 71.3f;

// A rectangle of asphalt, in metres as those of CobbledPlace.
struct AsphaltCut
{
    float middleX = 0.f;
    float middleY = 0.f;
    float halfWidth = 0.f;
    float halfLength = 0.f;
};

// Along the road the cuts repeat after this distance.
constexpr auto cutSpacing = 145.f;
constexpr auto cutsInEveryStreet =
    std::array {AsphaltCut {0.45f, 39.1f, 1.36f, 0.54f},
                AsphaltCut {-1.5f, 110.6f, 0.23f, 5.28f},
                AsphaltCut {2.08f, 62.2f, 0.46f, 1.63f}};

// Greene Street between Broome and Spring Street.
constexpr auto greenesCoreStart = -3.3f;
constexpr auto greenesCoreEnd = 148.3f;
constexpr auto cutsInGreenesCore =
    std::array {AsphaltCut {-0.47f, 86.94f, 0.612f, 0.62f},
                AsphaltCut {1.255f, 76.44f, 0.55f, 0.59f},
                AsphaltCut {1.27f, 77.29f, 0.167f, 0.83f}};

Float2 stretched(const Float2& value, float x, float y)
{
    return float2(value.x() * x, value.y() * y);
}

// x is east of the centre line, and y runs uptown.
struct CobbledPlace
{
    CobbledPlace(const Float3& place, const Float3& fromEye)
        : stepRight(dfdx(float2(fromEye.x(), 0.f - fromEye.z())))
        , stepDown(dfdy(float2(fromEye.x(), 0.f - fromEye.z())))
        , pixel(max(length(stepRight), length(stepDown)))
        , street(floor(place.x() / cobbledRoadSpacing + 0.5f))
        , metres(float2(place.x() - street * cobbledRoadSpacing,
                        street * shiftPerStreet - place.z()))
        , fromKerb(cobbledRoadHalfWidth - abs(metres.x()))
        , fromCrossing(distanceToCrossing(place.z()))
    {
    }

    static Float distanceToCrossing(const Float& z)
    {
        auto distanceTo = [&](const SohoRoad& road)
        { return abs(z - road.centre) - road.halfWidth; };

        auto nearest = distanceTo(sohoEastWestRoads.front());

        for (auto& road: sohoEastWestRoads)
            nearest = min(nearest, distanceTo(road));

        return nearest;
    }

    // How far the place moves from one pixel to the next.
    Float2 stepRight;
    Float2 stepDown;
    Float pixel;

    Float street;
    Float2 metres;
    Float fromKerb;

    // To the end of the stones, and negative beyond.
    Float fromCrossing;
};

struct CobbleNoise
{
    CobbleNoise(const Texture2D& noise, const CobbledPlace& place)
        : region(tapAt(noise, place, 0.8f, 0.28f))
        , block(tapAt(noise, place, 2.f, 1.12f))
        , grain(tapAt(noise, place, 36.f, 36.f))
        , fines(tapAt(noise, place, 131.f, 131.f))
    {
    }

    static Float4 tapAt(const Texture2D& noise,
                        const CobbledPlace& place,
                        float texelsPerMetreX,
                        float texelsPerMetreY)
    {
        auto lengthInTexels = [&](const Float2& step)
        { return length(stretched(step, texelsPerMetreX, texelsPerMetreY)); };

        constexpr auto smallestStep = 1e-4f;
        auto texels =
            max(lengthInTexels(place.stepRight), lengthInTexels(place.stepDown));
        auto level = max(log2(max(texels, smallestStep)), 0.f);

        return sampleLevel(noise,
                           stretched(place.metres,
                                     texelsPerMetreX / (float) groundNoiseSize,
                                     texelsPerMetreY / (float) groundNoiseSize),
                           level);
    }

    Float4 region;
    Float4 block;
    Float4 grain;
    Float4 fines;
};

// Where in the scans a place lies. Each course is shifted and stretched by its own
// amount, so that the scan's repeats do not show.
struct CobbleCourse
{
    CobbleCourse(const CobbledPlace& place, const CobbleNoise& noise)
        : detail(1.f - smoothstep(0.035f, 0.097f, place.pixel))
        , fromGutterStones(place.fromKerb + 0.027f * (noise.block.x() - 0.5f)
                           + 0.008f * (noise.grain.z() - 0.5f))
        , isGutter(select(fromGutterStones <= gutterStonesWidth, 1.f, 0.f))
    {
        auto warp = stretched(noise.block.zw() - 0.5f, 0.052f, 0.021f)
                    + stretched(noise.region.xy() - 0.5f, 0.238f, 0.123f)
                    + (noise.grain.xy() - 0.5f) * 0.0037f;

        auto bed =
            mix(place.metres + warp,
                float2(place.metres.y() + warp.x(), fromGutterStones + 0.078f),
                isGutter);

        auto unshifted = inScans(bed);
        auto row = unshifted.y() * coursesPerScan + 0.5f
                   + 0.049f * (noise.grain.x() - 0.5f)
                   + 0.028f * (noise.grain.y() - 0.5f);
        auto index = floor(row);
        auto isOdd = index - 2.f * floor(index * 0.5f);
        auto stretch = 0.846f + 0.294f * fract(index * 0.71821f);
        auto shift = fract(index * 0.32459f) + 0.042f * isOdd;

        inScan = float2(unshifted.x() * stretch + shift, unshifted.y());

        // Several courses in one pixel would flicker, each with its own shift, so
        // from there on the steps grow until they average the whole scan.
        auto growth = smoothstep(0.14f, 0.6f, place.pixel);
        auto trueRight = stepInScan(place.stepRight, stretch);
        auto trueDown = stepInScan(place.stepDown, stretch);
        auto wholeScanTowards = [](const Float& step)
        { return select(step < 0.f, -1.f, 1.f); };

        stepRight =
            mix(trueRight, float2(wholeScanTowards(trueRight.x()), 0.f), growth);
        stepDown =
            mix(trueDown, float2(0.f, wholeScanTowards(trueDown.y())), growth);

        auto fromMiddle = abs(fract(row) - 0.5f);
        auto besideGutter =
            1.f - smoothstep(0.f, 0.018f, abs(fromGutterStones - gutterStonesWidth));
        joint = max(smoothstep(0.437f, 0.498f, fromMiddle), besideGutter) * detail;
    }

    static Float2 inScans(const Float2& metres)
    {
        return stretched(metres, scansPerMetreAlong, scansPerMetreAcross);
    }

    Float2 stepInScan(const Float2& step, const Float& stretch) const
    {
        auto turned = inScans(mix(step, float2(step.y(), step.x()), isGutter));
        return float2(turned.x() * stretch, turned.y());
    }

    Float4 sampled(const Texture2D& scan, const SamplerBinding& sampler) const
    {
        return sampleGrad(scan, sampler, inScan, stepRight, stepDown);
    }

    // 1 up close and 0 where a stone is about as small as a pixel.
    Float detail;

    Float fromGutterStones;
    Float isGutter;
    Float2 inScan;
    Float2 stepRight;
    Float2 stepDown;
    Float joint;
};

struct CobbleProfile
{
    explicit CobbleProfile(const Float4& sampled)
        : occlusion(sampled.x())
        , roughness(sampled.y())
        , height(sampled.z())
    {
    }

    Float occlusion;
    Float roughness;
    Float height;
};

Float3 graniteOf(const Float3& scan,
                 const CobbleProfile& profile,
                 const CobbleCourse& course,
                 const CobbleNoise& noise)
{
    auto warmth = clamp(0.48f + 3.1f * (scan.x() - scan.z())
                            + 0.27f * (noise.block.x() - 0.5f),
                        0.04f,
                        0.93f);
    auto tint = float3(0.655f + 0.197f * warmth,
                       0.765f + 0.028f * warmth,
                       0.882f - 0.105f * warmth);
    auto grey = scan.x() * 0.34f + scan.y() * 0.48f + scan.z() * 0.18f;
    auto stone = mix(scan, float3(grey, grey, grey), 0.57f) * tint
                 * (smoothstep(-0.29f, 0.955f, profile.occlusion)
                    * (0.725f + 0.3f * profile.height));

    auto grit = 0.71f + 0.57f * noise.grain.y();
    auto bedding = float3(0.057f * grit, 0.049f * grit, 0.042f * grit);

    return mix(stone, bedding, 0.813f * course.joint);
}

// Where asphalt covers the stones: in straight cuts, at the ends of a block and where
// remnants of an older surface are left.
struct AsphaltCover
{
    AsphaltCover(const CobbledPlace& place,
                 const CobbleNoise& noise,
                 const Float& stoneHeight,
                 const Float& scratches)
        : raggedness(0.071f * (noise.grain.w() - 0.5f)
                     + 0.092f * (noise.block.y() - 0.5f))
        , halfPixel((abs(place.stepRight) + abs(place.stepDown)) * 0.5f)
        , toEdge(place.fromCrossing - 0.41f + 0.15f * (noise.block.z() - 0.5f)
                 + 0.032f * (noise.grain.w() - 0.5f))
        , share(max(remnants(place, noise, stoneHeight, scratches),
                    filled(toEdge, halfPixel.y())))
    {
        auto metres = float2(
            place.metres.x(),
            place.metres.y() - cutSpacing * floor(place.metres.y() / cutSpacing));

        for (auto& cut: cutsInEveryStreet)
            add(cut, metres);

        auto isInGreenesCore = abs(place.street) < 0.5f
                               && place.metres.y() > greenesCoreStart
                               && place.metres.y() < greenesCoreEnd;
        auto outOfReach = select(isInGreenesCore, 0.f, 2.f * cutSpacing);

        for (auto& cut: cutsInGreenesCore)
            add(cut, float2(metres.x() + outOfReach, metres.y()));
    }

    // A line thinner than a pixel keeps its average darkness.
    Float seamShade() const
    {
        constexpr auto reach = 0.07f;
        auto blurred = reach + max(halfPixel.x(), halfPixel.y());
        auto seam = (1.f - smoothstep(0.f, blurred, abs(toEdge))) * reach / blurred;
        return 1.f - 0.26f * seam;
    }

    static Float remnants(const CobbledPlace& place,
                          const CobbleNoise& noise,
                          const Float& stoneHeight,
                          const Float& scratches)
    {
        auto tar = 0.62f * noise.region.w() + 0.27f * noise.block.y()
                   + 0.12f * noise.grain.x() + 0.11f * (scratches - 0.26f);
        auto alongOldTrench =
            max(0.138f - 0.115f * abs(place.metres.x() + 1.58f), 0.f);
        auto alongKerb = 0.24f * (1.f - smoothstep(0.f, 0.27f, place.fromKerb));

        return smoothstep(0.786f,
                          0.882f,
                          tar + max(alongOldTrench, alongKerb)
                              + 0.21f * (0.6f - stoneHeight));
    }

    Float filled(const Float& outside, const Float& halfPixelAcross) const
    {
        return 1.f
               - smoothstep(0.f - 0.032f - halfPixelAcross,
                            0.023f + halfPixelAcross,
                            outside + raggedness);
    }

    // As much less as the cut is narrower than a pixel.
    Float filledAcross(const Float& outside,
                       const Float& halfPixelAcross,
                       float halfSize) const
    {
        return filled(outside, halfPixelAcross)
               * (halfSize / max(halfPixelAcross, halfSize));
    }

    void add(const AsphaltCut& cut, const Float2& metres)
    {
        auto outsideX = abs(metres.x() - cut.middleX) - cut.halfWidth;
        auto outsideY = abs(metres.y() - cut.middleY) - cut.halfLength;

        toEdge = min(toEdge, max(outsideX, outsideY));
        share = max(share,
                    min(filledAcross(outsideX, halfPixel.x(), cut.halfWidth),
                        filledAcross(outsideY, halfPixel.y(), cut.halfLength)));
    }

    // Metres.
    Float raggedness;
    Float2 halfPixel;

    // Metres to the nearest edge of a cut, negative inside.
    Float toEdge;

    // From 0 to 1.
    Float share;
};

Float3 asphaltOf(const CobbleProfile& profile,
                 const CobbleNoise& noise,
                 const Float& scratches)
{
    auto shade = 0.19f + 1.35f * scratches + 0.25f * noise.grain.x()
                 + 0.47f * noise.fines.x() + 0.2f * noise.block.y();
    auto chips = 0.11f * smoothstep(0.82f, 0.99f, noise.fines.z());
    auto dust = noise.region.y();
    auto channel = [&](float tar, float dusty)
    {
        return (tar * shade + chips) * (0.82f + 0.23f * profile.occlusion)
               + dusty * dust;
    };

    return float3(
        channel(0.073f, 0.014f), channel(0.071f, 0.012f), channel(0.068f, 0.01f));
}

Float oilOn(const CobbledPlace& place, const CobbleNoise& noise)
{
    return clamp(1.3f - abs(place.fromKerb - 1.f) * 0.89f, 0.f, 1.f)
           * smoothstep(
               0.46f, 0.88f, 0.45f * noise.block.x() + 0.55f * noise.region.z());
}

// Dust and dark grit gather along the kerb.
Float3 withKerbDirt(const Float3& ground,
                    const CobbledPlace& place,
                    const CobbleNoise& noise)
{
    auto dirt =
        exp(max(place.fromKerb, 0.f) * -4.1f) * (0.4f + 0.85f * noise.block.w());
    auto dust = dirt
                * (0.18f * smoothstep(0.56f, 0.88f, noise.grain.z())
                   + 0.24f * smoothstep(0.72f, 0.92f, noise.fines.y()));
    auto shaded = ground * mix(0.42f, 1.f, smoothstep(0.f, 0.37f, place.fromKerb));
    auto dusty = shaded + float3(dust, dust * 0.806f, dust * 0.593f);

    return dusty * (1.f - 0.457f * dirt * smoothstep(0.52f, 0.84f, noise.grain.x()));
}

Float3 normalOf(const Float4& sampled,
                const CobbledPlace& place,
                const CobbleCourse& course,
                const CobbleNoise& noise,
                const Float& asphaltShare)
{
    auto fromScan = sampled.xyz() * 2.f - 1.f;
    auto slope = stretched(fromScan.xy(), 0.715f, 1.278f)
                 * ((1.f - 0.86f * asphaltShare) * (1.f - 0.82f * course.joint));
    auto alongKerb = float2(0.f - slope.y() * sign(place.metres.x()), slope.x());
    auto grit = (noise.grain.xy() - 0.5f) * 0.2f
                + (float2(noise.fines.w(), noise.fines.z()) - 0.5f) * 0.4f;
    auto tilt = mix(slope, alongKerb, course.isGutter) + grit * asphaltShare
                + (noise.block.zw() - 0.5f) * 0.116f
                + (noise.fines.xy() - 0.5f) * (0.056f * course.detail);

    return normalize(float3(tilt.x(), fromScan.z(), 0.f - tilt.y()));
}
} // namespace

Cobbles::Cobbles()
    : noiseTexture(makeGroundNoise(cobbleNoiseSeed))
{
    noise.sampling = {TextureFilter::Linear, TextureAddressMode::Repeat};
    noise = noiseTexture;
    linearColours = noiseTexture;
    normals = noiseTexture;
    profile = noiseTexture;
    scanSampler = Device::shared().makeSampler({});
    isShown = 0.f;
}

void Cobbles::visit(ShaderVisitor& visitor)
{
    visitor("cobblesShown", isShown);

    // Direct3D has samplers in its first eight slots only.
    visitor("cobbleSampler", scanSampler);
    visitor("cobbleNoise", noise);
    visitor("cobbleColours", linearColours);
    visitor("cobbleNormals", normals);
    visitor("cobbleProfile", profile);
}

void Cobbles::show(const GroundTextures& textures)
{
    if (!textures.isValid())
        return;

    linearColours = textures.linearCobbles;
    normals = textures.cobbleNormals;
    profile = textures.cobbleProfile;
    scanSampler = textures.sampler;
    isShown = 1.f;
}

GroundFinish Cobbles::laidOver(ComposedProgram& program,
                               const GroundFinish& ground,
                               const Float& code,
                               const Float3& place,
                               const Float3& fromEye,
                               const GroundScans& scans) const
{
    auto here = CobbledPlace {place, fromEye};
    auto albedo = program.var(ground.albedo);
    auto unitNormal = program.var(ground.unitNormal);
    auto roughness = program.var(ground.roughness);

    auto isCobbled = abs(code * 255.f - (float) GroundCover::Cobbles) < 0.5f;

    auto lay = [&]
    {
        auto taps = CobbleNoise {noise, here};
        auto course = CobbleCourse {here, taps};
        auto scan = course.sampled(linearColours, scanSampler).xyz();
        auto stones = CobbleProfile {course.sampled(profile, scanSampler)};

        auto oil = oilOn(here, taps);
        auto patina = 0.73f + 0.25f * taps.region.z() + 0.15f * taps.block.y();
        auto scratches =
            scans.concrete({here.metres, here.stepRight, here.stepDown}, 0.52f).x();
        auto asphalt = AsphaltCover {here, taps, stones.height, scratches};
        auto surface = mix(graniteOf(scan, stones, course, taps),
                           asphaltOf(stones, taps, scratches),
                           asphalt.share)
                       * (patina * (1.f - 0.53f * oil) * asphalt.seamShade());
        auto speckle = 1.f + 0.23f * (taps.fines.x() - 0.5f) * course.detail;
        auto stoneRoughness =
            0.25f + 0.57f * stones.roughness - 0.24f * stones.height;

        albedo = withKerbDirt(surface, here, taps) * speckle;
        unitNormal = normalOf(
            course.sampled(normals, scanSampler), here, course, taps, asphalt.share);
        roughness = clamp(mix(stoneRoughness, 0.83f, asphalt.share) - 0.18f * oil
                              + 0.068f * course.joint,
                          0.3f,
                          0.91f);
    };

    program.ifThen(isCobbled && isShown > 0.5f, lay);
    return {albedo.get(), unitNormal.get(), roughness.get(), ground.metalness};
}
} // namespace blendiny::Render
