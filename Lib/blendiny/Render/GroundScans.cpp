// Ported from city/pavement.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
#include "GroundScans.h"

#include "GroundNoise.h"
#include "Mesh.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
constexpr auto asphaltScansPerMetre = 0.314f;
constexpr auto flagsScansPerMetre = 0.47f;
constexpr auto landScansPerMetre = 0.408f;
constexpr auto kerbScansPerMetre = 0.83f;
constexpr auto sohoStoneScansPerMetre = 0.59f;
constexpr auto lawnScansPerMetre = 0.396f;
constexpr auto thatchScansPerMetre = 0.313f;

// Averages over the scans, in linear light.
constexpr auto meanSlab = Vec3 {0.3013f, 0.2356f, 0.1792f};
constexpr auto meanAsphaltRock = Vec3 {0.2510f, 0.2340f, 0.2205f};
constexpr auto meanGrassScan = Vec3 {0.1579f, 0.1193f, 0.0483f};

// Smaller steps than the true ones keep the grain of a road crisp.
constexpr auto asphaltStepShare = 0.763f;
constexpr auto asphaltNormalStepShare = 0.859f;

Float4 scanned(const Texture2D& scan,
               const SamplerBinding& sampler,
               const ScannedPlace& place,
               float scansPerMetre,
               const Float2& shift,
               float stepShare = 1.f)
{
    return sampleGrad(scan,
                      sampler,
                      place.grid * scansPerMetre + shift,
                      place.stepRight * (scansPerMetre * stepShare),
                      place.stepDown * (scansPerMetre * stepShare));
}

// Turned by the angle, and scaled by the length, of (x, y).
ScannedPlace turnedBy(const ScannedPlace& place, float x, float y)
{
    auto turned = [&](const Float2& value)
    { return float2(value.x() * x + value.y() * y, value.y() * x - value.x() * y); };

    return {turned(place.grid), turned(place.stepRight), turned(place.stepDown)};
}

// With the grid's x and y swapped.
ScannedPlace mirrored(const ScannedPlace& place)
{
    auto swapped = [](const Float2& value) { return float2(value.y(), value.x()); };

    return {swapped(place.grid), swapped(place.stepRight), swapped(place.stepDown)};
}

// Keeps a share of the scan's own colour, and divides by the average.
Float3 concreteFactor(const Float3& slab, float saturation)
{
    auto channel = [&](const Float& value, float mean)
    {
        auto greyed = slab.y() + (value - slab.y()) * saturation;
        return greyed / (meanSlab.y + (mean - meanSlab.y) * saturation);
    };

    return float3(channel(slab.x(), meanSlab.x),
                  channel(slab.y(), meanSlab.y),
                  channel(slab.z(), meanSlab.z));
}

Float3 rockOf(const Float3& scan)
{
    auto channel = [](const Float& value, float pivot, float mean)
    { return max(value + (value - pivot) * 0.23f, 0.022f) / mean; };

    return float3(channel(scan.x(), 0.197f, meanAsphaltRock.x),
                  channel(scan.y(), 0.184f, meanAsphaltRock.y),
                  channel(scan.z(), 0.172f, meanAsphaltRock.z));
}

// Up close, pale stones stand out of the tar and their sockets are dark, which leaves
// the road a little paler.
Float exposedStones(const Float& tone, const Float& averagePixel)
{
    constexpr auto exposure = 0.8f;

    auto relief = exposure * (1.f - smoothstep(0.008f, 0.065f, averagePixel));
    auto quartz = smoothstep(0.217f, 0.338f, tone);
    auto pocket = 1.f - smoothstep(0.081f, 0.165f, tone);

    return 1.f + relief * (0.465f * quartz - 0.414f * pocket);
}
} // namespace

ScanFootprint::ScanFootprint(const ScannedPlace& place)
{
    auto right = length(place.stepRight);
    auto down = length(place.stepDown);
    auto turned = abs(place.stepRight.x() * place.stepDown.y()
                      - place.stepRight.y() * place.stepDown.x());

    shortest = min(right, down);
    longest = max(max(right, down) * 0.52f, 0.0005f);
    average = clamp(sqrt(turned) * 0.51f, longest * 0.32f, longest);
}

Float reliefShareOf(const ScannedPlace& place)
{
    return 1.f - 0.71f * smoothstep(0.021f, 0.12f, ScanFootprint {place}.longest);
}

GroundScans::GroundScans()
    : blank(makeGroundNoise())
{
    linearSlab = blank;
    linearAsphalt = blank;
    asphaltNormals = blank;
    linearGrass = blank;
    grassNormals = blank;
    scanSampler = Device::shared().makeSampler({});
    isShown = 0.f;
}

void GroundScans::visit(ShaderVisitor& visitor)
{
    visitor("groundScansShown", isShown);
    visitor("groundScanSampler", scanSampler);
    visitor("groundSlab", linearSlab);
    visitor("groundAsphalt", linearAsphalt);
    visitor("groundAsphaltNormals", asphaltNormals);
}

void GroundScans::visitWithoutSamplers(ShaderVisitor& visitor)
{
    visitor("groundGrass", linearGrass);
    visitor("groundGrassNormals", grassNormals);
}

void GroundScans::show(const GroundTextures& textures)
{
    if (!textures.isValid())
        return;

    linearSlab = textures.linearSlab;
    linearAsphalt = textures.linearAsphalt;
    asphaltNormals = textures.asphaltNormals;
    linearGrass = textures.linearGrass;
    grassNormals = textures.grassNormals;
    scanSampler = textures.sampler;
    isShown = 1.f;
}

Float GroundScans::visibleShare(const ScannedPlace& place) const
{
    return isShown
           * (1.f - smoothstep(0.045f, 0.13f, ScanFootprint {place}.shortest));
}

Float3 GroundScans::calmed(const Float3& colour, const ScannedPlace& place) const
{
    return (colour - 1.f) * visibleShare(place) + 1.f;
}

Float3 GroundScans::asphalt(const ScannedPlace& place,
                            const Float& turnedShare,
                            const Float& speckle) const
{
    auto noShift = place.grid * 0.f;
    auto scan = scanned(linearAsphalt,
                        scanSampler,
                        place,
                        asphaltScansPerMetre,
                        noShift,
                        asphaltStepShare)
                    .xyz();
    auto turned = scanned(linearAsphalt,
                          scanSampler,
                          turnedBy(place, 0.71f, 0.94f),
                          asphaltScansPerMetre,
                          noShift)
                      .xyz();
    auto stones = exposedStones(scan.y() + speckle, ScanFootprint {place}.average);

    return calmed(rockOf(mix(scan, turned, turnedShare)) * stones, place);
}

Float2 GroundScans::tilt(const Texture2D& normals,
                         const ScannedPlace& place,
                         float scansPerMetre,
                         float strength,
                         float stepShare) const
{
    auto normal =
        scanned(
            normals, scanSampler, place, scansPerMetre, place.grid * 0.f, stepShare)
                .xy()
            * 2.f
        - 1.f;

    return normal * (strength * reliefShareOf(place) * visibleShare(place));
}

Float2 GroundScans::asphaltTilt(const ScannedPlace& place) const
{
    constexpr auto strength = 1.34f;

    return tilt(asphaltNormals,
                place,
                asphaltScansPerMetre,
                strength,
                asphaltNormalStepShare);
}

Float3 GroundScans::flags(const ScannedPlace& place, const Float4& slabSeed) const
{
    auto paste = scanned(linearSlab,
                         scanSampler,
                         place,
                         flagsScansPerMetre,
                         float2(slabSeed.z(), slabSeed.x()))
                     .xyz();
    auto mortar = scanned(linearSlab,
                          scanSampler,
                          turnedBy(place, 0.164f, 0.177f),
                          1.f,
                          float2(slabSeed.y(), slabSeed.w()))
                      .xyz();
    auto isClose = 1.f - smoothstep(0.065f, 0.252f, ScanFootprint {place}.average);
    auto mixed = mix(paste, mortar, (0.156f + 0.358f * slabSeed.y()) * isClose);

    return calmed(concreteFactor(mixed, 0.163f), place);
}

Float3 GroundScans::land(const ScannedPlace& place) const
{
    auto slab =
        scanned(linearSlab, scanSampler, place, landScansPerMetre, place.grid * 0.f);
    return calmed(concreteFactor(slab.xyz(), 0.28f), place);
}

Float3 GroundScans::kerb(const ScannedPlace& place) const
{
    auto slab =
        scanned(linearSlab, scanSampler, place, kerbScansPerMetre, place.grid * 0.f);
    return calmed(concreteFactor(slab.xyz(), 0.29f), place);
}

Float3 GroundScans::sohoStone(const ScannedPlace& place) const
{
    constexpr auto saturation = 0.23f;
    constexpr auto average =
        Vec3 {meanSlab.y + (meanSlab.x - meanSlab.y) * saturation,
              meanSlab.y,
              meanSlab.y + (meanSlab.z - meanSlab.y) * saturation};

    auto slab = scanned(
        linearSlab, scanSampler, place, sohoStoneScansPerMetre, place.grid * 0.f);
    auto factor = calmed(concreteFactor(slab.xyz(), saturation), place);

    return float3(
        factor.x() * average.x, factor.y() * average.y, factor.z() * average.z);
}

Float3 GroundScans::concrete(const ScannedPlace& place, float scansPerMetre) const
{
    return scanned(linearSlab, scanSampler, place, scansPerMetre, place.grid * 0.f)
        .xyz();
}

Float3 GroundScans::grass(const ScannedPlace& place, const Float& thatchShare) const
{
    auto noShift = place.grid * 0.f;
    auto lawn = scanned(linearGrass, scanSampler, place, lawnScansPerMetre, noShift);
    auto thatch = scanned(
        linearGrass, scanSampler, mirrored(place), thatchScansPerMetre, noShift);
    auto mixed = mix(lawn.xyz(), thatch.xyz(), thatchShare);

    return calmed(float3(mixed.x() / meanGrassScan.x,
                         mixed.y() / meanGrassScan.y,
                         mixed.z() / meanGrassScan.z),
                  place);
}

Float2 GroundScans::grassTilt(const ScannedPlace& place) const
{
    constexpr auto strength = 0.63f;

    return tilt(grassNormals, place, lawnScansPerMetre, strength);
}
} // namespace blendiny::Render
