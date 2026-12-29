#include "WebP.h"

#include <webp/decode.h>

#include <algorithm>

namespace blendiny::Render
{
using eacp::Graphics::Image;

namespace
{
Image failedWebP(const char* reason, std::string* error)
{
    if (error != nullptr)
        *error = reason;

    return {};
}
} // namespace

Image decodeWebP(GameData::Bytes file, std::string* error)
{
    const auto numBytes = (std::size_t) file.size();
    auto features = WebPBitstreamFeatures {};

    if (WebPGetFeatures(file.data(), numBytes, &features) != VP8_STATUS_OK)
        return failedWebP("no valid WebP header", error);

    if (features.has_animation)
        return failedWebP("animated WebP files are not supported", error);

    if (std::min(features.width, features.height) <= 0
        || std::max(features.width, features.height) > maxWebPSide)
        return failedWebP("the WebP file has an unsupported size", error);

    auto image = Image {};
    auto* pixels = image.prepareForOverwrite(features.width, features.height);

    if (pixels == nullptr)
        return failedWebP("the WebP file has an unsupported size", error);

    const auto rowBytes = features.width * 4;
    const auto imageBytes = (std::size_t) rowBytes * (std::size_t) features.height;

    if (WebPDecodeRGBAInto(file.data(), numBytes, pixels, imageBytes, rowBytes)
        == nullptr)
        return failedWebP("the WebP file is damaged or cut short", error);

    return image;
}
} // namespace blendiny::Render
