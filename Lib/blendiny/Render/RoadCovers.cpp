// Ported from cpIron() in city/pavement.js in Blendi's Manhattan, MIT License, Copyright
// (c) 2026 Blendi. See THIRD_PARTY.md.
#include "RoadCovers.h"

#include "CityCastings.h"
#include "GroundNoise.h"
#include "LensCurves.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
// Turned at random, by the direction it takes the grid's x to.
struct CoverTurn
{
    explicit CoverTurn(const Float& seed)
        : axis(normalize(float2(seed * 0.f + 1.f, 1.79f * (seed - 0.5f))))
    {
    }

    Float2 ontoCover(const Float2& grid) const
    {
        return float2(axis.x() * grid.x() - axis.y() * grid.y(),
                      axis.y() * grid.x() + axis.x() * grid.y());
    }

    Float2 ontoGrid(const Float2& cover) const
    {
        return float2(axis.x() * cover.x() + axis.y() * cover.y(),
                      axis.x() * cover.y() - axis.y() * cover.x());
    }

    Float2 axis;
};

Bool hasMarks(const RoadCut& cut)
{
    // Of the cut that the cover lies in.
    constexpr auto narrowest = 0.913f;
    return cut.seed.z() > 0.744f && 0.448f + 1.162f * cut.seed.w() > narrowest;
}
} // namespace

RoadCovers::RoadCovers()
    : blank(makeGroundNoise())
{
    castings = blank;
    isShown = 0.f;
}

void RoadCovers::visit(ShaderVisitor& visitor)
{
    visitor("roadCoversShown", isShown);
    visitor("roadCastings", castings);
}

void RoadCovers::show(const GroundTextures& textures)
{
    if (!textures.isValid())
        return;

    castings = textures.cityCastings;
    isShown = 1.f;
}

Float RoadCovers::reachOf(const RoadCut& cut)
{
    return select(hasMarks(cut), 1.39f, 0.662f);
}

// Blue, ochre or orange strokes just outside the iron, worn by traffic.
Float3 RoadCovers::markedRoad(const Float3& road,
                              const RoadCut& cut,
                              const SamplerBinding& sampler,
                              const GroundNoiseTaps& taps,
                              const ScannedPlace& place) const
{
    constexpr auto drawingsPerMetre = 0.25f;
    constexpr auto edge = 0.972f;

    auto turn = CoverTurn {cut.seed.w()};
    auto smeared = turn.ontoCover(cut.fromMiddle) + (taps.chips.xy() - 0.5f) * 0.016f
                   + (taps.grit.zw() - 0.5f) * 0.011f;
    auto drawing = floor(cut.seed.y() * 3.999f);
    auto drawingRow = floor(drawing * 0.5f);
    auto upwards = float2(smeared.x(), 0.f - smeared.y());
    auto middle = float2(0.25f + 0.5f * (drawing - drawingRow * 2.f),
                         0.25f + 0.5f * drawingRow);
    auto chalk = sampleGrad(castings,
                            sampler,
                            middle + upwards * drawingsPerMetre,
                            turn.ontoCover(place.stepRight) * drawingsPerMetre,
                            turn.ontoCover(place.stepDown) * drawingsPerMetre)
                     .z();

    auto isInside = max(abs(smeared.x()), abs(smeared.y())) < edge;
    auto film = smoothstep(0.19f,
                           0.77f,
                           0.47f * taps.chips.w() + 0.32f * taps.grain.x()
                               + 0.21f * taps.grit.x());
    auto closeBy = 1.f - smoothstep(0.019f, 0.063f, ScanFootprint {place}.longest);
    auto share = select(hasMarks(cut) && isInside, isShown * 1.f, 0.f) * chalk
                 * (0.129f + 0.563f * film) * closeBy;

    auto age = cut.seed.z();
    auto ochreOrOrange = blended(
        {0.904f, 0.517f, 0.061f}, {0.949f, 0.138f, 0.036f}, step(0.922f, age));
    auto paint = mix(scaled({0.047f, 0.313f, 0.591f}, age * 0.f + 1.f),
                     ochreOrOrange,
                     step(0.808f, age));

    return mix(road, paint, share);
}

RoadSurface RoadCovers::laidInto(const RoadSurface& road,
                                 const RoadCut& cut,
                                 const SamplerBinding& sampler,
                                 const GroundNoiseTaps& taps,
                                 const ScannedPlace& place) const
{
    auto& grit = taps.grit;
    auto& chips = taps.chips;
    auto footprint = ScanFootprint {place};
    auto pixel = mix(footprint.average, footprint.longest, 0.364f);

    auto radius = 0.361f + 0.063f * cut.seed.y();
    auto age = cut.seed.z();
    auto turn = CoverTurn {cut.seed.w()};
    auto delta = turn.ontoCover(cut.fromMiddle);
    auto at = delta / radius;
    auto fromEdge = (length(at) - 1.f) * radius;
    auto pixelShare = pixel / radius;
    auto fade = isShown * (1.f - smoothstep(0.145f, 0.429f, pixelShare));

    // The patch around it is a feathered ring, or a milled square around new ones.
    auto isSquare = step(0.68f, age);
    auto frayed =
        fromEdge + 0.013f * (grit.w() - 0.5f) + 0.053f * (chips.y() - 0.5f);
    auto beyond = abs(delta) - radius;
    auto fromSquare = max(beyond.x(), beyond.y()) - 0.053f
                      + 0.042f * (chips.w() - 0.5f) + 0.031f * (grit.y() - 0.5f);
    auto disturbed = mix(groundLineAt(frayed, 0.081f + 0.137f * age, pixel),
                         1.f - smoothstep(-0.041f, 0.051f, fromSquare),
                         isSquare);
    auto binder = groundLineAt(mix(frayed - 0.014f, fromSquare, isSquare),
                               0.016f + 0.009f * chips.x(),
                               pixel);
    auto chip = smoothstep(0.422f, 0.81f, 0.52f * grit.z() + 0.48f * chips.w());
    auto looseGrit = groundLineAt(frayed - 0.063f, 0.067f, pixel) * chip;
    auto bed = groundLineAt(fromEdge - 0.028f, 0.047f, pixel);
    auto seated = smoothstep(0.185f, 0.76f, age);

    auto patch =
        markedRoad(road.tint, cut, sampler, taps, place)
            * max(1.f
                      - fade
                            * ((0.188f + 0.273f * seated) * disturbed
                               + 0.416f * binder + 0.391f * bed),
                  0.057f)
        + scaled({0.047f, 0.036f, 0.028f}, (looseGrit + 0.114f * disturbed) * fade);
    auto patchRoughness = road.roughness - 0.157f * fade * binder;

    // Some sewer covers have no small print: there the upper tread goes on.
    auto isElectric =
        step(0.326f, cut.seed.x()) * (1.f - step(0.539f, cut.seed.x()));
    auto isPlain = isElectric < 0.5f && age < 0.578f && at.y() > 0.185f;
    auto upwards = select(isPlain, -1.f, 1.f);

    auto onCasting = clamp(at, at * 0.f - 1.053f, at * 0.f + 1.053f);
    auto onAtlas =
        float2(0.25f + 0.5f * isElectric + cityCastingRadius * onCasting.x(),
               0.25f + cityCastingRadius * onCasting.y() * upwards);
    auto texelsPerMetre = cityCastingRadius / radius;
    auto stepRight = turn.ontoCover(place.stepRight) * texelsPerMetre;
    auto stepDown = turn.ontoCover(place.stepDown) * texelsPerMetre;

    auto heightAt = [&](float right, float down)
    {
        return sampleGrad(castings,
                          sampler,
                          float2(onAtlas.x() + right, onAtlas.y() + down),
                          stepRight,
                          stepDown)
            .x();
    };

    auto height = heightAt(0.f, 0.f);
    auto mask = (1.f - smoothstep(0.f - pixel, pixel, fromEdge)) * fade;

    auto oxide = smoothstep(
        0.19f, 0.76f, 0.59f * age + 0.233f * chips.x() + 0.177f * grit.x());
    auto crown = smoothstep(0.242f, 0.49f, height);
    auto patina = smoothstep(
        0.291f, 0.679f, 0.537f * chips.z() + 0.296f * grit.y() + 0.167f * age);
    auto treadPolish =
        smoothstep(0.392f, 0.834f, height) * (0.58f + 0.42f * grit.w());
    auto streak = smoothstep(0.636f, 0.862f, 0.56f * chips.w() + 0.44f * grit.w());

    auto whole = pixel * 0.f + 1.f;
    auto metal = blended({0.156f, 0.163f, 0.168f}, {0.193f, 0.131f, 0.097f}, oxide);
    metal =
        mix(metal, scaled({0.285f, 0.278f, 0.251f}, whole), treadPolish * 0.71f)
        * (0.082f
           + height * height * (0.852f + 0.309f * chips.y() + 0.539f * grit.y()));
    metal = mix(metal,
                scaled({0.077f, 0.044f, 0.023f}, whole),
                0.412f * patina * (1.f - treadPolish));
    metal = metal + scaled({0.841f, 0.856f, 0.852f}, 0.108f * streak * treadPolish);
    metal = metal * (1.f - 0.242f * chip * (1.f - treadPolish));

    // The joint around the lid traps dirt, and the frame's toe is always polished.
    auto joint = groundLineAt(fromEdge + 0.026f, 0.008f, pixel);
    auto toe = groundLineAt(fromEdge + 0.012f, 0.009f, pixel);
    auto toePolish = toe * (0.414f + 0.569f * chips.w());
    auto polish = max(treadPolish, toePolish);
    metal =
        metal * (1.f - 0.772f * joint) + scaled({0.171f, 0.165f, 0.148f}, toePolish);

    // Now and then paint of a utility's mark runs across.
    auto hasMark = (1.f - isElectric) * step(0.953f, age);
    auto fromMark =
        abs(delta.y() + 0.017f + 0.039f * delta.x() + 0.019f * (grit.z() - 0.5f));
    auto mark = hasMark * (1.f - smoothstep(0.029f, 0.072f, fromMark))
                * (1.f - smoothstep(0.178f, 0.29f, abs(delta.x()))) * crown
                * smoothstep(0.218f, 0.681f, 0.63f * chips.w() + 0.37f * grit.x());
    metal = mix(metal, scaled({0.582f, 0.072f, 0.19f}, whole), mark * 0.627f);

    constexpr auto reliefStep = 0.002f;
    auto rise = float2(height - heightAt(reliefStep, 0.f),
                       (heightAt(0.f, -reliefStep) - height) * upwards);
    auto slope = float2(0.054f * (grit.x() - 0.5f), 0.057f * (grit.y() - 0.5f))
                 + at * (0.218f * toe - 0.165f * joint)
                 + rise * (1.123f * (1.f - smoothstep(0.01f, 0.045f, pixelShare)));

    return {mix(patch, metal, mask),
            mix(patchRoughness, 0.606f - 0.317f * polish + 0.106f * oxide, mask),
            road.reliefShare * (1.f - mask),
            mix(road.tilt, turn.ontoGrid(slope) * reliefShareOf(place), mask),
            mix(road.metalness,
                (0.064f + 0.461f * polish) * (1.f - 0.617f * oxide),
                mask)};
}
} // namespace blendiny::Render
