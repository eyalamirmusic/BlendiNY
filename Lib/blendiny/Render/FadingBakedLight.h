#pragma once

#include "BakedLight.h"

#include <optional>

namespace blendiny::Render
{
// How much of its effect baked light has in a frame.
struct ShownBakedLight
{
    // Null for none. Must outlive the frame.
    const BakedLight* light = nullptr;

    // From 0 to 1.
    float share = 0.f;
};

// Baked light that arrives while the city is already seen, and so appears bit by
// bit. Main thread only.
class FadingBakedLight
{
public:
    static constexpr auto fadeSeconds = 2.f;

    void start(const BakedLightLevels& levels);

    void advance(float seconds);
    void finish();

    ShownBakedLight shown() const;

private:
    std::optional<BakedLight> light;
    float secondsShown = 0.f;
};
} // namespace blendiny::Render
