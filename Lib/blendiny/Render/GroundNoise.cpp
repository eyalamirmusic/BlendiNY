#include "GroundNoise.h"

namespace blendiny::Render
{
eacp::Vector<std::uint8_t> groundNoiseBytes(std::uint32_t seed)
{
    constexpr auto multiplier = 1664525u;
    constexpr auto increment = 1013904223u;
    constexpr auto numChannels = 4;

    auto bytes = eacp::Vector<std::uint8_t> {};
    bytes.resize(groundNoiseSize * groundNoiseSize * numChannels);

    auto state = seed;

    for (auto& byte: bytes)
    {
        state = state * multiplier + increment;
        byte = (std::uint8_t) (state >> 24);
    }

    return bytes;
}

eacp::GPU::Texture makeGroundNoise(std::uint32_t seed)
{
    auto descriptor = eacp::GPU::TextureDescriptor {};
    descriptor.width = groundNoiseSize;
    descriptor.height = groundNoiseSize;
    descriptor.mipmapped = true;

    auto bytes = groundNoiseBytes(seed);
    return eacp::GPU::Device::shared().makeTexture(descriptor, bytes.data());
}
} // namespace blendiny::Render
