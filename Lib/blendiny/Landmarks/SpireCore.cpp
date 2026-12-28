#include "SpireCore.h"

#include <algorithm>

namespace blendiny::Landmarks
{
void addSpireCore(eacp::Vector<ThinBar>& bars,
                  std::span<const Lathe::Ring> profile,
                  Shapes::SrgbColour colour)
{
    constexpr auto shareInsideFlatSides = 0.95f;

    for (auto index = std::size_t {1}; index < profile.size(); ++index)
    {
        auto& low = profile[index - 1];
        auto& high = profile[index];
        auto narrowest = 2.f * std::min(low.radius, high.radius);

        bars.add({.from = {0.f, low.height, 0.f},
                  .to = {0.f, high.height, 0.f},
                  .thickness = narrowest * shareInsideFlatSides,
                  .farThickness = low.radius + high.radius,
                  .colour = colour,
                  .isRound = true});
    }
}
} // namespace blendiny::Landmarks
