#include "LightMeter.h"

#include "SceneRadiance.h"
#include "ScreenDither.h"

#include <EACPModelsBlocks/Program/ShaderHelpers.h>

#include <cmath>
#include <numbers>

namespace blendiny::Render
{
using namespace eacp::GPU;
using EACPModels::Blocks::luminanceOf;

namespace
{
constexpr auto numPlaces = 24;

// The places wind around the pixel by this angle, ever further away.
const auto turnPerPlace = std::atan2(0.67549f, -0.73737f);

float pixelsAway(int place)
{
    const auto along = ((float) place + 0.5f) / (float) numPlaces;
    return 1.4f + 29.f * along * along;
}

NearbyLight lightAtPlace(const Float3& radiance)
{
    constexpr auto halfBright = 0.205f;
    constexpr auto glowsAbove = 0.68f;
    constexpr auto mostGlow = 3.f;

    auto luminance = max(luminanceOf(radiance), 0.f);

    return {luminance / (luminance + halfBright),
            clamp(radiance - glowsAbove, 0.f, mostGlow)};
}
} // namespace

NearbyLight lightNear(Uniform<Texture2D>& scene,
                      const Float2& pixel,
                      const Float2& imageSize)
{
    scene.sampling.filter = TextureFilter::Linear;

    auto firstAngle = 2.f * std::numbers::pi_v<float> * ditherAt(pixel);

    auto lightAt = [&](int place)
    {
        auto angle = firstAngle + turnPerPlace * (float) place;
        auto offset = float2(cos(angle), sin(angle)) * pixelsAway(place);
        auto stored = sampleLevel(scene, (pixel + offset) / imageSize, 0.f).xyz();

        return lightAtPlace(radianceFromScene(stored));
    };

    auto sum = lightAt(0);

    for (auto place = 1; place < numPlaces; ++place)
    {
        auto light = lightAt(place);
        sum.brightness = sum.brightness + light.brightness;
        sum.glow = sum.glow + light.glow;
    }

    return {sum.brightness / (float) numPlaces, sum.glow};
}
} // namespace blendiny::Render
