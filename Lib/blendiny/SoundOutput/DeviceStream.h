#pragma once

#include "AudioStream.h"

namespace blendiny::SoundOutput
{
// Plays through the system's default output, and moves along when that changes.
eacp::OwningPointer<AudioStream> makeDeviceStream();

// Runs a real audio thread at a device's pace, but is heard nowhere.
eacp::OwningPointer<AudioStream> makeSimulatedStream();
} // namespace blendiny::SoundOutput
