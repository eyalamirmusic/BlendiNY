#include "GroundNoiseTaps.h"

#include "GroundNoise.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
// The average of GroundNoiseTaps::damp up close. From afar the noise is even, and
// even noise is dry.
constexpr auto meanDamp = 0.064f;
} // namespace

GroundNoiseTaps::GroundNoiseTaps(const Texture2D& noise,
                                 const Float2& place,
                                 const Float& pixel)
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
    , patina(0.844f + 0.178f * large.x() + 0.094f * wear.y() + 0.055f * grain.z())
{
}

Float4 GroundNoiseTaps::tapAt(const Texture2D& noise,
                              const Float2& place,
                              const Float& pixel,
                              float texelsPerMetre,
                              float offset)
{
    auto level = max(log2(pixel * (2.f * texelsPerMetre)), 0.f);
    return sampleLevel(
        noise, (place * texelsPerMetre + offset) / (float) groundNoiseSize, level);
}

Float4 groundCellNoise(const Texture2D& noise, const Float2& cell)
{
    return sampleLevel(noise, (cell + 0.5f) / (float) groundNoiseSize, 0.f);
}

Float groundLineAt(const Float& distance, const Float& halfWidth, const Float& pixel)
{
    auto edge =
        smoothstep(max(halfWidth - pixel, 0.f), halfWidth + pixel, abs(distance));
    return (1.f - edge) * min(halfWidth / pixel, 1.f);
}

Float groundLineAt(const Float& distance, float halfWidth, const Float& pixel)
{
    return groundLineAt(distance, pixel * 0.f + halfWidth, pixel);
}
} // namespace blendiny::Render
