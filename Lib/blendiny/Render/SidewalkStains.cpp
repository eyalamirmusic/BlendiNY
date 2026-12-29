// Ported from city/pavement.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
#include "SidewalkStains.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
// Slabs of one pour, along each side.
constexpr auto slabsPerPour = 3.f;
constexpr auto pourSize = slabsPerPour * flagsSize;

constexpr auto gumCellsPerMetre = 4.27f;

// The average of the dirt's factor up close, over the noise.
constexpr auto meanWornShade = 0.9916f;
} // namespace

SidewalkStains::SidewalkStains(const Texture2D& noise,
                               const GroundNoiseTaps& taps,
                               const ScannedPlace& place,
                               const Float4& slab,
                               const SlabJoints& joints)
{
    auto footprint = ScanFootprint {place};
    auto slabPixel = mix(footprint.average, footprint.longest, 0.425f);
    auto slabsVisible = 1.f - smoothstep(0.039f, 0.151f, slabPixel);
    auto gumVisible = 1.f - smoothstep(0.021f, 0.12f, footprint.longest);

    auto intoPour = fract(place.grid / pourSize);
    auto pour = groundCellNoise(noise, floor(place.grid / pourSize));
    auto pourEdges = SlabJoints {(0.5f - abs(intoPour - 0.5f)) * pourSize - 0.019f,
                                 joints.pixels};

    auto soaked = smoothstep(0.48f,
                             0.805f,
                             0.36f * taps.wear.z() + 0.31f * taps.grain.z()
                                 + 0.27f * taps.chips.x() + 0.06f * taps.grit.y());
    auto grime = smoothstep(0.39f,
                            0.78f,
                            0.438f * taps.wear.x() + 0.35f * taps.grain.y()
                                + 0.212f * taps.chips.y());
    auto old = smoothstep(0.32f, 0.87f, 0.42f * slab.x() + 0.58f * pour.z());
    auto fresh = smoothstep(0.671f, 0.878f, 0.45f * slab.y() + 0.55f * pour.x());
    auto graphite =
        smoothstep(0.437f, 0.784f, 0.46f * pour.w() + 0.21f * taps.large.y());

    dampEdge = joints.darkness(0.061f) * soaked;

    auto sludge = pourEdges.darkness(0.041f) * (0.196f + 0.804f * grime);
    auto wear = slabsVisible * (0.357f + 0.427f * old + 0.176f * graphite);
    wornShade = (1.f - wear * (0.51f * sludge + 0.27f * joints.darkness(0.019f)))
                / (1.f - (1.f - meanWornShade) * slabsVisible);

    auto cell = place.grid * gumCellsPerMetre;
    auto seed = groundCellNoise(noise, floor(cell));
    auto fromMiddle = fract(cell) - 0.224f - 0.552f * seed.xy();
    auto across = fromMiddle.x() * 0.237f;
    auto along = fromMiddle.y() * 0.307f + across * (seed.z() - 0.711f);
    auto distance = length(float2(across, along)) + 0.014f * (taps.grit.w() - 0.5f)
                    + 0.009f * (taps.chips.y() - 0.5f);

    auto trodden =
        smoothstep(0.199f,
                   0.641f,
                   0.57f * taps.wear.w() + 0.28f * taps.large.z() + 0.15f * grime);
    auto chance = 0.041f + 0.061f * old;
    auto strength = select(seed.z() > 1.f - chance, 1.f, 0.f) * gumVisible
                    * (0.43f + 0.57f * trodden) * (1.f - 0.683f * fresh);
    auto radius = 0.012f + 0.022f * seed.y();
    auto pixel = mix(footprint.average, footprint.longest, 0.217f);

    gum = groundLineAt(distance, radius, pixel) * strength;
    gumRim = groundLineAt(distance - radius, 0.0034f, pixel) * strength * 0.069f
             * taps.grit.x();

    auto isPale = smoothstep(0.746f, 0.962f, seed.w());
    auto channel = [&](float darkest, float pale)
    {
        auto dark = darkest + 0.042f * seed.x();
        return dark + (pale - dark) * isPale;
    };
    gumColour = float3(
        channel(0.014f, 0.369f), channel(0.013f, 0.342f), channel(0.012f, 0.313f));
}

Float3 SidewalkStains::withGum(const Float3& sidewalk) const
{
    return mix(sidewalk, gumColour, gum * 0.934f) + gumRim;
}

Float SidewalkStains::smoothness() const
{
    return 0.128f * gum + 0.159f * dampEdge;
}
} // namespace blendiny::Render
