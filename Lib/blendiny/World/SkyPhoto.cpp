#include "SkyPhoto.h"

#include "LittleEndian.h"

#include <eacp/Core/Utils/Zip.h>

#include <stdexcept>

namespace blendiny::World
{
namespace
{
constexpr auto headerSize = 12;
constexpr auto photoMagic = std::uint32_t {0x31304850};
constexpr auto numColours = 3;

SkyPhoto readHeader(GameData::Bytes file)
{
    if (file.size() < headerSize)
        throw std::runtime_error("daylight.bin is truncated");

    if (readLittleEndian32(file, 0) != photoMagic)
        throw std::runtime_error("daylight.bin does not start with PH01");

    auto photo = SkyPhoto {};
    photo.width = readLittleEndian16(file, 4);
    photo.height = readLittleEndian16(file, 6);
    photo.sunColumn = readLittleEndian16(file, 8);
    photo.sunRow = readLittleEndian16(file, 10);

    if (photo.sunColumn >= photo.width || photo.sunRow >= photo.height)
        throw std::runtime_error("daylight.bin's sun is outside its picture");

    return photo;
}

// In the file, each row starts afresh and holds steps from texel to texel.
void addColour(SkyPhoto& photo, GameData::Bytes steps, int colour)
{
    for (auto row = 0; row < photo.height; ++row)
    {
        auto value = std::uint8_t {};

        for (auto column = 0; column < photo.width; ++column)
        {
            auto texel = row * photo.width + column;
            value = (std::uint8_t) (value + steps[texel]);
            photo.texels[texel * SkyPhoto::bytesPerTexel + colour] = value;
        }
    }
}
} // namespace

SkyPhoto SkyPhoto::decode(GameData::Bytes file)
{
    auto photo = readHeader(file);
    auto deflated =
        GameData::Bytes {file.data() + headerSize, file.size() - headerSize};
    auto steps = eacp::Zip::decompress(deflated);

    if (!steps)
        throw std::runtime_error("daylight.bin's picture is truncated or corrupt");

    auto numTexels = (std::int64_t) photo.width * photo.height;

    if ((std::int64_t) steps->getSize() != numTexels * numColours)
        throw std::runtime_error("daylight.bin's picture does not match its size");

    photo.texels.resize((int) numTexels * bytesPerTexel, 255);

    for (auto colour = 0; colour < numColours; ++colour)
        addColour(
            photo, {steps->data() + colour * numTexels, (int) numTexels}, colour);

    return photo;
}

SkyPhoto SkyPhoto::embedded()
{
    return decode(GameData::get("data/daylight.bin"));
}
} // namespace blendiny::World
