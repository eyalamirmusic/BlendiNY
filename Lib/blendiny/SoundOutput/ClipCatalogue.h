#pragma once

#include <blendiny/Sound/Mixer.h>

#include <string>
#include <string_view>

namespace blendiny::SoundOutput
{
struct NamedClip
{
    double getSeconds() const;

    // Lower case with dashes, fit for a file name.
    std::string name;

    Sound::ClipPtr clip;
    bool looping = false;

    // The highest gain, up to 1, at which it plays alone without clipping. The
    // game's mixer needs no such care: its limiter handles loud clips.
    float fullGain = 1.f;
};

using ClipCatalogue = eacp::Vector<NamedClip>;

// Every clip of the city and of the player's car. Slow: it computes them all.
ClipCatalogue makeClipCatalogue();

// Null if no clip has that name.
Sound::ClipPtr findClip(const ClipCatalogue& catalogue, std::string_view name);
} // namespace blendiny::SoundOutput
