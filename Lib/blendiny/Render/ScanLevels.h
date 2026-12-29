#pragma once

#include <eacp/GPU/GPU.h>

#include <string>

namespace blendiny::Render
{
// An embedded square JPEG or WebP scan with every smaller level, sRGB formats
// averaged in linear light. Rows start at the bottom of the picture, so the
// original's coordinates fit as they are. Slow, but safe to call from any thread.
// Throws std::runtime_error when the scan cannot be decoded or has another size.
eacp::GPU::MipChain embeddedScanLevels(const std::string& name,
                                       int size,
                                       eacp::GPU::TextureFormat format);
} // namespace blendiny::Render
