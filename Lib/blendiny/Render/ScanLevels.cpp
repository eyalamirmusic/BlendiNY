#include "ScanLevels.h"

#include "WebP.h"

#include <blendiny/GameData/GameData.h>

#include <eacp/Graphics/Image/Image.h>

#include <stdexcept>

namespace blendiny::Render
{
namespace
{
eacp::Graphics::Image decodedScan(const std::string& name)
{
    using namespace eacp::Graphics;

    auto file = GameData::get(name);
    auto error = std::string {};
    auto scan = name.ends_with(".webp")
                    ? decodeWebP(file, &error)
                    : Image::decode(file.data(),
                                    (int) file.size(),
                                    ImageDecodeOptions {.rawData = true},
                                    &error);

    if (!scan.isValid())
        throw std::runtime_error(name + " cannot be decoded: " + error);

    return scan;
}
} // namespace

eacp::GPU::MipChain embeddedScanLevels(const std::string& name,
                                       int size,
                                       eacp::GPU::TextureFormat format)
{
    using namespace eacp::Graphics;

    auto scan = decodedScan(name);

    if (scan.width() != size || scan.height() != size)
        throw std::runtime_error(name + " has an unexpected size");

    auto fromTheBottom = applyOrientation(scan, ImageOrientation::mirrorVertical);

    return eacp::GPU::buildMipChain(
        fromTheBottom.pixels().data(), size, size, format);
}
} // namespace blendiny::Render
