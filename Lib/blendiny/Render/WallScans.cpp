// Ported from city/walls.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
#include "WallScans.h"

#include "ScanLevels.h"
#include "WallShader.h"

#include <array>

namespace blendiny::Render
{
using namespace eacp::GPU;
using EACPModels::Blocks::ComposedProgram;

namespace
{
constexpr auto wallScanFormat = TextureFormat::RGBA8Unorm;

// Metres to a pixel.
constexpr auto wallScanStartsFading = 0.049f;
constexpr auto wallScanIsGone = 0.19f;
constexpr auto clinkerRunsAreGone = 0.064f;

Texture uploadedWallScan(const MipChain& chain, int size)
{
    const auto descriptor = TextureDescriptor {.width = size,
                                               .height = size,
                                               .format = wallScanFormat,
                                               .mipLevels = chain.levelCount()};

    auto levels = eacp::Vector<TextureSubresource> {};

    for (auto level = 0; level < chain.levelCount(); ++level)
        levels.add({.level = level, .pixels = chain.level(level)});

    return Device::shared().makeTextureFromSubresources(descriptor, levels);
}

Sampler makeWallScanSampler()
{
    auto descriptor = SamplerDescriptor {};
    descriptor.addressU = SamplerAddressMode::Repeat;
    descriptor.addressV = SamplerAddressMode::Repeat;
    descriptor.minFilter = SamplerFilter::Linear;
    descriptor.magFilter = SamplerFilter::Linear;
    descriptor.mipFilter = SamplerMipFilter::Linear;
    descriptor.maxAnisotropy = 6;

    return Device::shared().makeSampler(descriptor);
}

Texture makeBlankWallScan()
{
    constexpr auto grey = std::array<std::uint8_t, 4> {128, 128, 128, 255};
    auto descriptor = TextureDescriptor {};
    descriptor.width = 1;
    descriptor.height = 1;

    return Device::shared().makeTexture(descriptor, grey.data());
}

Bool isAshlar(const BuildingFields& building)
{
    auto type = building.type();
    auto tint = building.tint();

    return tint >= 16u && tint <= 27u && type != loft && type != midCenturyOffice
           && type != curtainWall;
}

// One of sixteen ways to lay the scans, by building.
struct WallScanKey
{
    explicit WallScanKey(const BuildingFields& building)
        : key(building.seed % 103u % 16u)
        , number(toFloat(key))
        , jitter(fract(number * 0.3843f) - 0.5f)
        , scale(1.f + 0.096f * jitter)
        , flip(select(key % 2u == 1u, -1.f, 1.f))
        , isCommonBrick(key % 5u >= 3u)
    {
    }

    UInt key;
    Float number;

    // From -0.5 to 0.5.
    Float jitter;

    Float scale;
    Float flip;

    // Of a brick wall.
    Bool isCommonBrick;
};

// A place on a scan that repeats at every whole number, and the steps to the next
// pixel.
struct WallScanPlace
{
    WallScanPlace(const CoursedPlace& wall,
                  const Float2& repeatsPerMetre,
                  const WallScanKey& key)
    {
        auto rate = float2(repeatsPerMetre.x() * key.flip, repeatsPerMetre.y());

        place = wall.metres * rate
                + float2(fract(key.number * 0.346f), fract(key.number * 0.614f));
        stepRight = wall.stepRight * rate;
        stepDown = wall.stepDown * rate;
    }

    Float4 sampled(const Texture2D& scan,
                   const SamplerBinding& sampler,
                   const Float2& shift) const
    {
        return sampleGrad(scan, sampler, place + shift, stepRight, stepDown);
    }

    Float4 sampled(const Texture2D& scan, const SamplerBinding& sampler) const
    {
        return sampleGrad(scan, sampler, place, stepRight, stepDown);
    }

    Float2 place;
    Float2 stepRight;
    Float2 stepDown;
};

// Which bricks of the scan lie where, so that its repeat does not show.
struct BrickShuffle
{
    Float2 shift;

    // From -0.5 to 0.5: how warm and light a run of bricks is.
    Float temper;
};

// Moves pairs of bricks by whole bricks along and by an even number of courses, so
// that the joints of a running bond stay in line.
BrickShuffle
    shuffledPairs(const Float2& place, const WallScanKey& key, const Float& pixel)
{
    constexpr auto bricksPerCourse = 6.f;
    constexpr auto courses = 20.f;
    constexpr auto firstUpright = 0.223f;

    auto course = floor(place.y() * courses);
    auto isOffset = fract((course + 1.f) * 0.5f);
    auto brick = floor(place.x() * bricksPerCourse - firstUpright - isOffset);

    auto cell = fract(
        float3(floor(brick * 0.5f) * 0.103f, course * 0.174f, key.number * 0.143f));
    auto mixed = cell + dot(cell, float3(cell.y(), cell.z(), cell.x()) + 24.829f);
    auto random = fract(float3((mixed.x() + mixed.y()) * mixed.z(),
                               (mixed.x() + mixed.z()) * mixed.y(),
                               (mixed.y() + mixed.z()) * mixed.x()));

    auto shift = float2(floor(random.x() * bricksPerCourse) / bricksPerCourse,
                        floor(random.y() * courses * 0.5f) / (courses * 0.5f));

    return {shift, (random.z() - 0.5f) * (1.f - smoothstep(0.024f, 0.086f, pixel))};
}

// Runs of clinker that show the scan a little further along.
struct ClinkerRun
{
    Float share;
    BrickShuffle shuffle;
};

ClinkerRun
    clinkerRunAt(const Float2& place, const WallScanKey& key, const Float& pixel)
{
    constexpr auto courses = 39.f;

    auto isClose = 1.f - smoothstep(0.027f, clinkerRunsAreGone, pixel);
    auto band = fract(floor(place.y() * courses) * 0.414213f + key.number * 0.733f);
    auto sector = place.x() * 0.517f + band;

    auto share = smoothstep(0.232f, 0.264f, abs(fract(sector) - 0.5f)) * isClose;
    auto shift = float2(select(band > 0.58f, -0.186f, 0.186f), 0.f);
    auto temper = (fract(sector * 0.417f + band) - 0.5f) * 0.64f * isClose;

    return {share, {shift, temper}};
}

// What a scan holds at one pixel.
struct WallScanReading
{
    WallScanReading(ComposedProgram& program, const Float& none)
        : texel(program.var(float4(none, none, none, none)))
        , temper(program.var(none))
    {
    }

    Var<Float4> texel;
    Var<Float> temper;
};

void readClinker(ComposedProgram& program,
                 WallScanReading& reading,
                 const Texture2D& scan,
                 const SamplerBinding& sampler,
                 const WallScanPlace& onScan,
                 const WallScanKey& key,
                 const Float& pixel)
{
    reading.texel = onScan.sampled(scan, sampler);

    auto readOtherRuns = [&]
    {
        auto run = clinkerRunAt(onScan.place, key, pixel);
        auto other = onScan.sampled(scan, sampler, run.shuffle.shift);
        reading.texel = mix(reading.texel.get(), other, run.share);
        reading.temper = run.shuffle.temper;
    };

    program.ifThen(pixel < clinkerRunsAreGone, readOtherRuns);
}
} // namespace

WallScanLevels WallScanLevels::embedded()
{
    return {.clinker = embeddedScanLevels(
                "data/wall-clinker.webp", clinkerScanSize, wallScanFormat),
            .commonBrick = embeddedScanLevels(
                "data/wall-common.webp", commonBrickScanSize, wallScanFormat),
            .ashlar = embeddedScanLevels(
                "data/wall-ashlar.webp", ashlarScanSize, wallScanFormat)};
}

WallScanTextures::WallScanTextures(const WallScanLevels& levels)
    : clinker(uploadedWallScan(levels.clinker, clinkerScanSize))
    , commonBrick(uploadedWallScan(levels.commonBrick, commonBrickScanSize))
    , ashlar(uploadedWallScan(levels.ashlar, ashlarScanSize))
    , sampler(makeWallScanSampler())
{
}

bool WallScanTextures::isValid() const
{
    return clinker.isValid() && commonBrick.isValid() && ashlar.isValid()
           && sampler.isValid();
}

void WallScans::load()
{
    blank.emplace(makeBlankWallScan());
    clinker = *blank;
    commonBrick = *blank;
    ashlar = *blank;
    scanSampler = Device::shared().makeSampler({});
    isShown = 0.f;
}

void WallScans::visit(ShaderVisitor& visitor)
{
    visitor("wallScansShown", isShown);
    visitor("wallScanSampler", scanSampler);
    visitor("wallClinker", clinker);
    visitor("wallCommonBrick", commonBrick);
    visitor("wallAshlar", ashlar);
}

void WallScans::show(const WallScanTextures& textures)
{
    if (!textures.isValid())
        return;

    clinker = textures.clinker;
    commonBrick = textures.commonBrick;
    ashlar = textures.ashlar;
    scanSampler = textures.sampler;
    isShown = 1.f;
}

Float3 WallScans::laidOver(ComposedProgram& program,
                           const Float3& generated,
                           const Float3& pigment,
                           const BuildingFields& building,
                           const CoursedPlace& place) const
{
    auto colour = program.var(generated);
    auto pixel = program.var(max(length(place.stepRight), length(place.stepDown)));
    auto isStone = isAshlar(building);

    auto lay = [&]
    {
        auto key = WallScanKey {building};
        auto reading = WallScanReading {program, pixel.get() * 0.f};

        auto readAshlar = [&]
        {
            auto repeatHeight = 2.24f + 0.81f * fract(0.37f * key.number);
            auto rate = float2(key.scale / 3.f, key.scale / repeatHeight);
            auto onScan = WallScanPlace {place, rate, key};
            reading.texel = onScan.sampled(ashlar, scanSampler);
        };

        auto readCommonBrick = [&]
        {
            auto rate = float2(key.scale / 1.296f, key.scale / 1.422f);
            auto onScan = WallScanPlace {place, rate, key};
            auto shuffle = shuffledPairs(onScan.place, key, pixel.get());
            reading.texel = onScan.sampled(commonBrick, scanSampler, shuffle.shift);
            reading.temper = shuffle.temper;
        };

        auto readBrick = [&]
        {
            auto rate = float2(key.scale / 2.86f, key.scale / 2.86f);
            auto onScan = WallScanPlace {place, rate, key};
            auto readRuns = [&]
            {
                readClinker(program,
                            reading,
                            clinker,
                            scanSampler,
                            onScan,
                            key,
                            pixel.get());
            };

            program.ifThen(key.isCommonBrick, readCommonBrick, readRuns);
        };

        program.ifThen(isStone, readAshlar, readBrick);

        auto scan = reading.texel.get();
        auto tone = 0.299f * scan.x() + 0.587f * scan.y() + 0.114f * scan.z() - 0.5f;
        auto strength =
            select(isStone, 1.61f, select(key.isCommonBrick, 1.53f, 1.71f));
        auto firing = clamp(1.f + tone * strength, 0.414f, 1.57f);
        auto temper = reading.temper.get();
        auto faces = pigment
                     * float3(firing + 0.287f * temper,
                              firing + 0.371f * temper,
                              firing + 0.404f * temper);

        auto paste =
            0.885f + 0.35f * pigment.x() + 0.89f * tone + 0.22f * key.jitter;
        auto pointing = float3(0.223f * paste, 0.202f * paste, 0.169f * paste);
        auto mortar = (1.f - scan.w()) * select(key.isCommonBrick, 0.96f, 0.91f);

        auto share =
            1.f - smoothstep(wallScanStartsFading, wallScanIsGone, pixel.get());
        colour = mix(generated, mix(faces, pointing, mortar), share);
    };

    auto isMasonry = isBrick(building) || isStone;
    program.ifThen(isMasonry && isShown > 0.5f && pixel.get() < wallScanIsGone, lay);

    return colour.get();
}
} // namespace blendiny::Render
