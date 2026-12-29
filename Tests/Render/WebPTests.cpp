#include <blendiny/GameData/GameData.h>
#include <blendiny/Render/ScanLevels.h>
#include <blendiny/Render/WebP.h>

#include <eacp/Core/Utils/Strings.h>

#include <NanoTest/NanoTest.h>

#include <array>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace WebPTests
{
using namespace nano;
using namespace blendiny::Render;
using blendiny::GameData::Bytes;
using eacp::Graphics::Image;
using FileBytes = eacp::Vector<std::uint8_t>;
using StoredTexel = std::array<int, 4>;

namespace
{
constexpr auto channels = 4;

struct ScanFile
{
    const char* name;
    int size;
};

constexpr auto scanFiles =
    std::array {ScanFile {"data/wall-clinker.webp", 1024},
                ScanFile {"data/wall-common.webp", 640},
                ScanFile {"data/wall-ashlar.webp", 768},
                ScanFile {"data/wall-mineral.webp", 1024},
                ScanFile {"data/city-pave-asphalt-diff.webp", 1024},
                ScanFile {"data/city-pave-asphalt-nor_gl.webp", 512},
                ScanFile {"data/city-pave-grass-diff.webp", 1024},
                ScanFile {"data/city-pave-grass-nor_gl.webp", 512}};

Image decoded(const char* name)
{
    return decodeWebP(blendiny::GameData::get(name));
}

FileBytes copyOf(const char* name)
{
    auto file = blendiny::GameData::get(name);
    auto copy = FileBytes {};

    for (auto byte: file)
        copy.add(byte);

    return copy;
}

StoredTexel texelAt(const Image& image, int x, int y)
{
    auto* texel = image.pixels().data() + (y * image.width() + x) * channels;
    return {texel[0], texel[1], texel[2], texel[3]};
}

double shareOfAlpha(const Image& image, int lowest, int highest)
{
    auto count = 0;

    for (auto y = 0; y < image.height(); ++y)
        for (auto x = 0; x < image.width(); ++x)
        {
            auto alpha = texelAt(image, x, y)[3];
            count += alpha >= lowest && alpha <= highest ? 1 : 0;
        }

    return (double) count / (image.width() * image.height());
}

void checkFailsCleanly(Bytes file)
{
    auto error = std::string {};
    auto image = decodeWebP(file, &error);

    check(!image.isValid());
    check(!error.empty());
}

void checkFailsCutTo(const FileBytes& file, int numBytes)
{
    auto cut = FileBytes {};

    for (auto index = 0; index < numBytes; ++index)
        cut.add(file[index]);

    checkFailsCleanly({cut.data(), (std::size_t) cut.size()});
}

FileBytes losslessHeader(int width, int height)
{
    constexpr auto signature = std::uint8_t {0x2f};
    const auto sizeBits =
        (std::uint32_t) (width - 1) | (std::uint32_t) (height - 1) << 14;

    auto file = FileBytes {};

    for (auto byte: {'R', 'I', 'F', 'F', '\x12', '\0', '\0', '\0', 'W',  'E',
                     'B', 'P', 'V', 'P', '8',    'L',  '\5', '\0', '\0', '\0'})
        file.add((std::uint8_t) byte);

    file.add(signature);

    for (auto shift: {0, 8, 16, 24})
        file.add((std::uint8_t) (sizeBits >> shift));

    file.add(0);
    return file;
}
} // namespace

auto tWebPSizes = test("WebP/everyScanDecodesToItsSize") = []
{
    for (auto& file: scanFiles)
    {
        auto error = std::string {};
        auto image = decodeWebP(blendiny::GameData::get(file.name), &error);

        check(error.empty(), file.name);
        check(image.width() == file.size, file.name);
        check(image.height() == file.size, file.name);
        check(image.pixels().size() == file.size * file.size * channels, file.name);
    }
};

auto tWebPJoints = test("WebP/alphaSpansMortarAndBrick") = []
{
    constexpr auto mortar = 51;
    constexpr auto brick = 255;

    for (auto* name: {"data/wall-clinker.webp", "data/wall-common.webp"})
    {
        auto image = decoded(name);

        check(shareOfAlpha(image, 0, mortar - 1) == 0.0, name);
        check(shareOfAlpha(image, mortar, mortar) > 0.04, name);
        check(shareOfAlpha(image, brick, brick) > 0.6, name);
    }
};

auto tWebPOpaque = test("WebP/scansWithoutAlphaAreOpaque") = []
{
    for (auto* name: {"data/wall-ashlar.webp", "data/city-pave-grass-diff.webp"})
        check(shareOfAlpha(decoded(name), 255, 255) == 1.0, name);
};

// The expected values are from dwebp 1.6.0 and Pillow 12.3.0.
auto tWebPTexels = test("WebP/texelsMatchAnotherDecoder") = []
{
    auto clinker = decoded("data/wall-clinker.webp");
    check(texelAt(clinker, 0, 0) == StoredTexel {166, 157, 183, 85});
    check(texelAt(clinker, 1023, 0) == StoredTexel {168, 151, 159, 85});
    check(texelAt(clinker, 0, 1023) == StoredTexel {173, 130, 183, 51});
    check(texelAt(clinker, 515, 341) == StoredTexel {79, 130, 54, 255});

    auto common = decoded("data/wall-common.webp");
    check(texelAt(common, 0, 0) == StoredTexel {135, 120, 139, 51});
    check(texelAt(common, 323, 213) == StoredTexel {145, 133, 139, 255});

    auto mineral = decoded("data/wall-mineral.webp");
    check(texelAt(mineral, 1023, 0) == StoredTexel {151, 182, 149, 188});
    check(texelAt(mineral, 515, 341) == StoredTexel {145, 123, 117, 140});

    auto ashlar = decoded("data/wall-ashlar.webp");
    check(texelAt(ashlar, 0, 767) == StoredTexel {159, 157, 185, 255});

    auto asphalt = decoded("data/city-pave-asphalt-diff.webp");
    check(texelAt(asphalt, 515, 341) == StoredTexel {156, 150, 145, 255});

    auto grassNormals = decoded("data/city-pave-grass-nor_gl.webp");
    check(texelAt(grassNormals, 259, 170) == StoredTexel {140, 134, 229, 255});
};

auto tWebPCutShort = test("WebP/filesCutShortFail") = []
{
    for (auto* name: {"data/wall-common.webp", "data/city-pave-asphalt-nor_gl.webp"})
    {
        const auto file = copyOf(name);

        for (auto numBytes: {0, 1, 12, 20, 40, file.size() / 2, file.size() - 1})
            checkFailsCutTo(file, numBytes);
    }
};

auto tWebPGarbage = test("WebP/garbageFails") = []
{
    checkFailsCleanly({});
    checkFailsCleanly(blendiny::GameData::get("LICENSE"));
    checkFailsCleanly(blendiny::GameData::get("data/greene-street-pave.jpg"));

    auto damaged = copyOf("data/wall-common.webp");
    constexpr auto headerBytes = 30;

    for (auto index = headerBytes; index < damaged.size(); ++index)
        damaged[index] = (std::uint8_t) (index * 151 + 43);

    checkFailsCleanly({damaged.data(), (std::size_t) damaged.size()});
};

auto tWebPTooLarge = test("WebP/tooLargeASizeFailsBeforeDecoding") = []
{
    auto reasonFor = [](int width, int height)
    {
        auto file = losslessHeader(width, height);
        auto error = std::string {};

        check(
            !decodeWebP({file.data(), (std::size_t) file.size()}, &error).isValid());
        return error;
    };

    const auto unsupported = reasonFor(16383, 16383);

    check(eacp::Strings::contains(unsupported, "unsupported size"));
    check(reasonFor(maxWebPSide + 1, 1) == unsupported);
    check(reasonFor(1, maxWebPSide + 1) == unsupported);
    check(reasonFor(maxWebPSide, 1) != unsupported);
};

auto tWebPLevels = test("WebP/scanLevelsStartAtTheBottomAndKeepAlphaStraight") = []
{
    constexpr auto size = 640;
    constexpr auto rowBytes = size * channels;

    auto image = decoded("data/wall-common.webp");
    auto chain = embeddedScanLevels(
        "data/wall-common.webp", size, eacp::GPU::TextureFormat::RGBA8Unorm);

    check(chain.levelCount() == 10);

    auto* bottomRow = image.pixels().data() + (size - 1) * rowBytes;
    check(std::memcmp(chain.level(0), bottomRow, rowBytes) == 0);

    for (auto channel = 0; channel < channels; ++channel)
    {
        auto sum = 0;

        for (auto y: {size - 1, size - 2})
            for (auto x: {0, 1})
                sum += texelAt(image, x, y)[channel];

        check(std::abs(chain.levels[1][channel] - sum / 4.0) <= 1.0);
    }
};

auto tWebPWrongSize = test("WebP/scanLevelsRefuseAnotherSize") = []
{
    auto refused = false;

    try
    {
        embeddedScanLevels(
            "data/wall-common.webp", 1024, eacp::GPU::TextureFormat::RGBA8Unorm);
    }
    catch (const std::runtime_error&)
    {
        refused = true;
    }

    check(refused);
};
} // namespace WebPTests
