#include "BuildingLook.h"

#include <blendiny/GameData/GameData.h>

#include <eacp/Core/Utils/Base64.h>
#include <eacp/Core/Utils/Strings.h>

#include <algorithm>
#include <array>
#include <stdexcept>
#include <string>

namespace blendiny::Shapes
{
namespace
{
constexpr auto warehouse = 0;
constexpr auto castIronLoft = 3;
constexpr auto ribbonWindows = 6;
constexpr auto curtainWall = 7;
constexpr auto utility = 9;

constexpr auto numFinishes = 8;
constexpr auto numCoatings = 11;
constexpr auto firstMetalTint = 28;
constexpr auto numMetalTints = 4;

constexpr auto palette = std::to_array<std::uint32_t>({
    0x904e3c, 0xa85d43, 0x773e32, 0x925340, 0x77463e, 0x965c4f, 0x673f39, 0xab694b,
    0xb38a61, 0xc39669, 0xbb9d76, 0xd2b897, 0xa38b6c, 0xc7ab81, 0xad8260, 0x977053,
    0xd9cbbb, 0xbfb6a7, 0xdbd7c9, 0xc3b49a, 0xada8a0, 0xc9c2b4, 0xe2dacc, 0xc5b2a5,
    0x765246, 0x8e6754, 0x655553, 0x646462, 0x565859, 0x68716e, 0x41454a, 0x869298,
});

struct Envelope
{
    int bin = 0;
    int type = 0;
    int tint = 0;
};

constexpr auto envelopes = std::to_array<Envelope>({
    {1000020, 7, 0},  {1000021, 7, 1},  {1000018, 7, 2},  {1000029, 7, 3},
    {1000005, 7, 4},  {1001068, 7, 5},  {1001027, 7, 6},  {1001021, 7, 7},
    {1088795, 7, 8},  {1088797, 7, 9},  {1083346, 7, 10}, {1082634, 4, 9},
    {1000044, 4, 18}, {1083375, 5, 20}, {1083377, 5, 21}, {1083378, 5, 17},
    {1065475, 5, 7},  {1080815, 5, 9},  {1087842, 5, 11}, {1087238, 5, 5},
    {1085789, 5, 7},  {1000301, 5, 14}, {1000061, 5, 12}, {1000544, 5, 9},
    {1065089, 5, 8},  {1000053, 5, 14}, {1024904, 1, 22}, {1036055, 1, 21},
});

struct Finish
{
    int bin = 0;
    int finish = 0;
};

constexpr auto finishes = std::to_array<Finish>({
    {1000874, 0},
    {1001137, 2},
    {1001162, 3},
    {1000876, 4},
    {1090257, 5},
    {1001163, 6},
});

constexpr auto exposures = std::to_array<ExposedWalls>({
    {1089791, 102.5f, 46.2f},
    {1090860, 68.1f, 68.1f},
    {1075702, 130.4f, 130.4f},
    {1000018, 18.9f, 18.9f},
});

template <typename Rows>
auto findRow(const Rows& rows, int bin)
{
    return std::ranges::find_if(rows, [&](auto& row) { return row.bin == bin; });
}

class StyleReader
{
public:
    explicit StyleReader(std::string_view bytesToUse)
        : bytes(bytesToUse)
    {
    }

    bool isAtEnd() const { return bytes.empty(); }

    int readBinStep()
    {
        constexpr auto maxBits = 28;
        auto step = std::uint32_t {0};

        for (auto shift = 0; shift < maxBits; shift += 7)
        {
            auto byte = readByte();
            step |= (byte & 127u) << shift;

            if (byte < 128u)
                return (int) step;
        }

        throw std::runtime_error("the style table has an oversized BIN");
    }

    std::uint32_t readStyle()
    {
        auto low = readByte();
        auto middle = readByte();
        auto high = readByte();
        return low | middle << 8 | high << 16;
    }

private:
    std::uint32_t readByte()
    {
        if (isAtEnd())
            throw std::runtime_error("the style table ends inside an entry");

        auto byte = (std::uint8_t) bytes.front();
        bytes.remove_prefix(1);
        return byte;
    }

    std::string_view bytes;
};

int seedOf(const World::Building& building)
{
    return building.bin % 65536;
}

int usualFinish(int seed, int tint)
{
    return (seed + 3 * tint) % numFinishes;
}

int finishOf(const World::Building& building, int tint)
{
    auto row = findRow(finishes, building.bin);

    return row != finishes.end() ? row->finish : usualFinish(seedOf(building), tint);
}

int exceptionOf(const World::Building& building)
{
    auto row = findRow(exposures, building.bin);

    return row != exposures.end() ? (int) (row - exposures.begin()) + 1 : 0;
}

bool keepsItsVariant(int type)
{
    return type == ribbonWindows || type == curtainWall || type == utility;
}

int tintOf(const World::Building& building, const StyleTable& styles)
{
    if (keepsItsVariant(building.type))
        return building.paletteVariant;

    return styles.tintOf(building.bin).value_or(building.paletteVariant);
}
} // namespace

StyleTable::StyleTable(std::string_view base64)
{
    constexpr auto highestBin = 9'999'999;

    auto bytes = eacp::Base64::decode(base64);

    if (!bytes)
        throw std::runtime_error("the style table is not valid base64");

    auto reader = StyleReader {*bytes};
    auto bin = 0;

    while (!reader.isAtEnd())
    {
        bin += reader.readBinStep();

        if (bin > highestBin)
            throw std::runtime_error("the style table has an oversized BIN");

        styles[bin] = reader.readStyle();
    }
}

StyleTable StyleTable::embedded()
{
    auto text = GameData::get("city/style.base64");

    return StyleTable {{(const char*) text.data(), (std::size_t) text.size()}};
}

int StyleTable::size() const
{
    return (int) styles.size();
}

std::optional<int> StyleTable::tintOf(int bin) const
{
    constexpr auto tintBits = 31u;
    constexpr auto noTint = 31;

    auto style = styles.find(bin);

    if (style == styles.end())
        return {};

    auto tint = (int) (style->second & tintBits);

    return tint != noTint ? std::optional {tint} : std::nullopt;
}

eacp::Span<const ExposedWalls> exposedWalls()
{
    return {exposures.data(), (int) exposures.size()};
}

int wallTypeOf(const World::Building& building)
{
    auto envelope = findRow(envelopes, building.bin);

    return envelope != envelopes.end() ? envelope->type : building.type;
}

BuildingLook lookOf(const World::Building& building, const StyleTable& styles)
{
    auto look = BuildingLook {};
    auto envelope = findRow(envelopes, building.bin);
    auto hasEnvelope = envelope != envelopes.end();

    look.seed = seedOf(building);
    look.type = wallTypeOf(building);
    look.tint = hasEnvelope ? envelope->tint : tintOf(building, styles);
    look.finish = finishOf(building, look.tint);
    look.exception = exceptionOf(building);

    return look;
}

BuildingLook sohoLookOf(const World::Building& building)
{
    auto look = BuildingLook {};
    auto isIron = eacp::Strings::contains(building.material, "Iron");

    look.seed = seedOf(building);
    look.type = isIron ? castIronLoft : warehouse;
    look.tint = building.paletteVariant;
    look.finish = usualFinish(look.seed, look.tint);

    return look;
}

SrgbColour wallColourOf(const BuildingLook& look)
{
    auto isCoated = look.type == curtainWall && look.tint < numCoatings;
    auto index = isCoated ? firstMetalTint + look.tint % numMetalTints : look.tint;
    auto colour = palette.at((std::size_t) index);

    return {(std::uint8_t) (colour >> 16),
            (std::uint8_t) (colour >> 8),
            (std::uint8_t) colour};
}
} // namespace blendiny::Shapes
