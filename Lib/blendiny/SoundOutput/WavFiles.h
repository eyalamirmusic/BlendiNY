#pragma once

#include "MixedScene.h"

#include <eacp/Core/Utils/FilePath.h>

namespace blendiny::SoundOutput
{
// 32-bit float files, so samples keep their exact values, even beyond -1 to 1. Both
// throw std::runtime_error if the file cannot be written.
void writeWav(const eacp::FilePath& path, const Sound::Clip& clip);
void writeWav(const eacp::FilePath& path, const StereoRecording& recording);

// Writes each clip once through as <name>.wav, and the scene as mixed-scene.wav.
// Creates the folder if needed and replaces files with those names. Returns how
// many it wrote. Throws std::runtime_error.
int writeAllSounds(const eacp::FilePath& folder, const ClipCatalogue& catalogue);
} // namespace blendiny::SoundOutput
