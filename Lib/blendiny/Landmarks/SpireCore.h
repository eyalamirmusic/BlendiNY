#pragma once

#include "Landmark.h"

#include <span>

namespace blendiny::Landmarks
{
// Bars that keep a slender lathe with this profile visible from afar, one from each
// ring to the next. Close by they are hidden inside it. The rings must rise.
void addSpireCore(eacp::Vector<ThinBar>& bars,
                  std::span<const Lathe::Ring> profile,
                  Shapes::SrgbColour colour);
} // namespace blendiny::Landmarks
