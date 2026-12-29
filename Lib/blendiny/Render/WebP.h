#pragma once

#include <blendiny/GameData/GameData.h>

#include <eacp/Graphics/Image/Image.h>

#include <string>

namespace blendiny::Render
{
// Texels along the longer side of the largest picture that decodeWebP accepts.
constexpr auto maxWebPSide = 4096;

// The bytes as stored: rows start at the top of the picture, alpha is straight and
// colours are not converted. A file that is malformed, cut short, animated or too
// large gives an invalid image and sets *error when given. Any thread.
eacp::Graphics::Image decodeWebP(GameData::Bytes file, std::string* error = nullptr);
} // namespace blendiny::Render
