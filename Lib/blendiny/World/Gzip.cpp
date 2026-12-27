#include "Gzip.h"

#include "LittleEndian.h"

#include <miniz.h>

#include <stdexcept>

namespace blendiny::World
{
namespace
{
constexpr auto gzipHeaderSize = 10;
constexpr auto gzipTrailerSize = 8;
constexpr auto largestDeflateRatio = std::uint64_t {1032};

bool hasPlainGzipHeader(GameData::Bytes member)
{
    constexpr auto deflateMethod = 8;
    constexpr auto noOptionalFields = 0;

    return member[0] == 0x1f && member[1] == 0x8b && member[2] == deflateMethod
           && member[3] == noOptionalFields;
}
} // namespace

std::string inflateGzip(GameData::Bytes member)
{
    if (member.size() < gzipHeaderSize + gzipTrailerSize)
        throw std::runtime_error("the gzip data is truncated");

    if (!hasPlainGzipHeader(member))
        throw std::runtime_error("not a plain gzip member");

    auto deflatedSize =
        (std::size_t) (member.size() - gzipHeaderSize - gzipTrailerSize);
    auto trailerOffset = member.size() - gzipTrailerSize;
    auto expectedChecksum = readLittleEndian32(member, trailerOffset);
    auto inflatedSize = readLittleEndian32(member, trailerOffset + 4);

    if (inflatedSize > deflatedSize * largestDeflateRatio)
        throw std::runtime_error("the gzip data is truncated or corrupt");

    auto inflated = std::string(inflatedSize, '\0');
    auto written = tinfl_decompress_mem_to_mem(inflated.data(),
                                               inflated.size(),
                                               member.data() + gzipHeaderSize,
                                               deflatedSize,
                                               0);

    if (written != inflated.size())
        throw std::runtime_error("the gzip data is truncated or corrupt");

    auto checksum = mz_crc32(MZ_CRC32_INIT,
                             reinterpret_cast<const unsigned char*>(inflated.data()),
                             inflated.size());

    if (checksum != expectedChecksum)
        throw std::runtime_error("the gzip checksum does not match");

    return inflated;
}
} // namespace blendiny::World
