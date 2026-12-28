#include "Common.h"

#include <blendiny/World/SkyPhoto.h>

#include <eacp/Core/Utils/Zip.h>

#include <algorithm>
#include <array>
#include <string_view>

using namespace nano;
using namespace blendiny;

namespace SkyPhotoTests
{
using FileBytes = eacp::Vector<std::uint8_t>;

constexpr auto headerBytes = 12;

// 3 texels wide and 2 high, with the sun in column 2 of row 1.
constexpr auto smallHeader = std::array<std::uint8_t, headerBytes> {
    'P', 'H', '0', '1', 3, 0, 2, 0, 2, 0, 1, 0};

// Steps along each row: all of red, then green, then blue.
constexpr auto smallSteps = std::array<std::uint8_t, 18> {
    10, 5, 255, 200, 100, 1, 0, 0, 7, 1, 1, 1, 255, 1, 1, 128, 128, 0};

FileBytes fileOf(const std::array<std::uint8_t, headerBytes>& header,
                 GameData::Bytes steps)
{
    auto file = FileBytes {};

    for (auto byte: header)
        file.add(byte);

    for (auto byte: eacp::Zip::compress(steps))
        file.add(byte);

    return file;
}

std::string errorFromPhoto(GameData::Bytes file)
{
    return WorldTests::errorFrom([&] { World::SkyPhoto::decode(file); });
}

std::string errorWithHeader(const std::array<std::uint8_t, headerBytes>& header)
{
    auto file = fileOf(header, smallSteps);
    return errorFromPhoto(file);
}

auto tSmallPhoto = test("SkyPhoto/addsUpTheStepsAlongEachRow") = []
{
    auto file = fileOf(smallHeader, smallSteps);
    auto photo = World::SkyPhoto::decode(file);

    check(photo.width == 3 && photo.height == 2);
    check(photo.sunColumn == 2 && photo.sunRow == 1);

    constexpr auto expected = std::array<std::uint8_t, 24> {
        10,  0, 255, 255, 15, 0, 0, 255, 14, 7, 1, 255, //
        200, 1, 128, 255, 44, 2, 0, 255, 45, 3, 0, 255};

    check(std::ranges::equal(photo.texels, expected));
};

auto tTruncatedPhoto = test("SkyPhoto/truncationAtAnyLengthIsAnError") = []
{
    auto file = fileOf(smallHeader, smallSteps);

    for (auto length = 0; length < file.size(); ++length)
    {
        auto expected = length < headerBytes
                            ? "daylight.bin is truncated"
                            : "daylight.bin's picture is truncated or corrupt";

        check(errorFromPhoto({file.data(), length}) == expected);
    }
};

auto tMalformedPhoto = test("SkyPhoto/malformedFileIsAnError") = []
{
    auto otherFormat = smallHeader;
    otherFormat[0] = 'Q';
    check(errorWithHeader(otherFormat) == "daylight.bin does not start with PH01");

    auto sunOutside = smallHeader;
    sunOutside[8] = 3;
    check(errorWithHeader(sunOutside)
          == "daylight.bin's sun is outside its picture");

    auto taller = smallHeader;
    taller[6] = 3;
    check(errorWithHeader(taller)
          == "daylight.bin's picture does not match its size");
};

auto tEmbeddedPhoto = test("SkyPhoto/embeddedPhotoIsWhole") = []
{
    auto photo = World::SkyPhoto::embedded();

    check(photo.width == 2048 && photo.height == 512);
    check(photo.sunColumn == 1218 && photo.sunRow == 239);
    check(photo.texels.size() == 2048 * 512 * World::SkyPhoto::bytesPerTexel);
};
} // namespace SkyPhotoTests
