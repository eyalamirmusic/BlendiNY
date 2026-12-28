#include "Zlib.h"

#include <miniz.h>

#include <stdexcept>

namespace blendiny::World
{
eacp::Vector<std::uint8_t> inflateZlib(GameData::Bytes stream, int inflatedSize)
{
    auto streamSize = (std::size_t) stream.size();

    if (inflatedSize < 0
        || (std::uint64_t) inflatedSize > streamSize * largestDeflateRatio)
        throw std::runtime_error("the zlib data is truncated or corrupt");

    auto inflated = eacp::Vector<std::uint8_t> {};
    inflated.resize(inflatedSize);

    auto numRead = streamSize;
    auto numWritten = (std::size_t) inflatedSize;
    auto inflater = tinfl_decompressor {};
    tinfl_init(&inflater);

    auto status = tinfl_decompress(&inflater,
                                   stream.data(),
                                   &numRead,
                                   inflated.data(),
                                   inflated.data(),
                                   &numWritten,
                                   TINFL_FLAG_PARSE_ZLIB_HEADER
                                       | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);

    if (status == TINFL_STATUS_HAS_MORE_OUTPUT)
        throw std::runtime_error("the zlib data is longer than expected");

    if (status != TINFL_STATUS_DONE)
        throw std::runtime_error("the zlib data is truncated or corrupt");

    if (numWritten != (std::size_t) inflatedSize)
        throw std::runtime_error("the zlib data is shorter than expected");

    if (numRead != streamSize)
        throw std::runtime_error("there are bytes after the zlib data");

    return inflated;
}
} // namespace blendiny::World
