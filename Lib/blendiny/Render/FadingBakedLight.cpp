#include "FadingBakedLight.h"

#include <algorithm>

namespace blendiny::Render
{
void FadingBakedLight::start(const BakedLightLevels& levels)
{
    light.emplace(levels);
    secondsShown = 0.f;
}

void FadingBakedLight::advance(float seconds)
{
    if (light.has_value())
        secondsShown = std::min(secondsShown + seconds, fadeSeconds);
}

void FadingBakedLight::finish()
{
    advance(fadeSeconds);
}

ShownBakedLight FadingBakedLight::shown() const
{
    if (!light.has_value() || !light->isValid())
        return {};

    const auto progress = secondsShown / fadeSeconds;
    return {&*light, progress * progress * (3.f - 2.f * progress)};
}
} // namespace blendiny::Render
