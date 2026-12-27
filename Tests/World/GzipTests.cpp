#include "Common.h"

#include <blendiny/World/Gzip.h>
#include <blendiny/World/TileArchive.h>
#include <blendiny/World/TileDecoder.h>

using namespace nano;
using namespace blendiny;

namespace GzipTests
{
constexpr auto tileKey = World::TileKey {-5, 2};

GameData::Bytes firstMember()
{
    auto range = World::TileArchive::embedded().range(tileKey);
    return {GameData::get("data/world.pak").data() + range.offset, range.length};
}

eacp::Vector<std::uint8_t> copyOf(GameData::Bytes bytes)
{
    auto copy = eacp::Vector<std::uint8_t> {};

    for (auto byte: bytes)
        copy.add(byte);

    return copy;
}

auto tInflates = test("Gzip/inflatesAWholeMember") = []
{ check(World::inflateGzip(firstMember()).size() == 26510); };

auto tTruncated = test("Gzip/truncationAtAnyLengthNamesTheTile") = []
{
    auto member = firstMember();

    for (auto length = 0; length < member.size(); length += 97)
    {
        auto message = WorldTests::errorFrom(
            [&] { World::decodeTile(tileKey, {member.data(), length}); });

        check(message.starts_with("tile -5_2: "));
    }
};

auto tCorruptHeader = test("Gzip/rejectsAnotherFormat") = []
{
    auto bytes = copyOf(firstMember());
    bytes[0] = 0;

    check(WorldTests::errorFrom([&] { World::inflateGzip(bytes); })
          == "not a plain gzip member");
};

auto tCorruptChecksum = test("Gzip/rejectsAWrongChecksum") = []
{
    auto bytes = copyOf(firstMember());
    bytes[bytes.size() - 8] ^= 1;

    check(WorldTests::errorFrom([&] { World::inflateGzip(bytes); })
          == "the gzip checksum does not match");
};

auto tCorruptSize = test("Gzip/rejectsAnImpossibleSize") = []
{
    auto bytes = copyOf(firstMember());
    bytes.back() = 0xff;

    check(WorldTests::errorFrom([&] { World::inflateGzip(bytes); })
          == "the gzip data is truncated or corrupt");
};
} // namespace GzipTests
