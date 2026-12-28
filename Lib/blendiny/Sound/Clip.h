#pragma once

#include <eacp/Core/Utils/Containers.h>

namespace blendiny::Sound
{
// Mono samples, nominally -1 to 1.
struct Clip
{
    int sampleRate = 24000;
    eacp::Vector<float> samples;
};
} // namespace blendiny::Sound
