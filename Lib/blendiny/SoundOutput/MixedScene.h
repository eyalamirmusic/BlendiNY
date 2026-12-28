#pragma once

#include "ClipCatalogue.h"

namespace blendiny::SoundOutput
{
struct StereoRecording
{
    int sampleRate = 48000;
    eacp::Vector<float> left {};
    eacp::Vector<float> right {};
};

// Twelve seconds through the whole mixer, always the same: a walk along a street
// while a car passes from left to right, a menu that holds the city from 8 to 9.5 s,
// and a mute at 11 s that only a menu sound gets through. The catalogue must hold
// every clip.
StereoRecording recordMixedScene(const ClipCatalogue& catalogue, int sampleRate);
} // namespace blendiny::SoundOutput
