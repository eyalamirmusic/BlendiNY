#include "RoofColours.h"

#include "LittleEndian.h"

#include <stdexcept>

namespace blendiny::World
{
namespace
{
constexpr auto surveyHeaderSize = 8;
constexpr auto roofColoursMagic = std::uint32_t {0x31464352};
constexpr auto bytesPerRoof = 8;
constexpr auto unusedConfidenceBits = 3;
} // namespace

RoofColours::RoofColours(GameData::Bytes survey)
{
    if (survey.size() < surveyHeaderSize)
        throw std::runtime_error("roof-color.bin is truncated");

    if (readLittleEndian32(survey, 0) != roofColoursMagic)
        throw std::runtime_error("roof-color.bin does not start with RCF1");

    auto numRoofs = (std::int64_t) readLittleEndian32(survey, 4);

    if (surveyHeaderSize + numRoofs * bytesPerRoof != (std::int64_t) survey.size())
        throw std::runtime_error("roof-color.bin's size does not match its count");

    for (auto index = 0; index < (int) numRoofs; ++index)
    {
        auto offset = surveyHeaderSize + index * bytesPerRoof;
        auto confidence = survey[offset + 7] >> unusedConfidenceBits;

        if (confidence < lowestUsableConfidence)
            continue;

        auto bin = (int) readLittleEndian32(survey, offset);

        colours[bin] = {.red = survey[offset + 4],
                        .green = survey[offset + 5],
                        .blue = survey[offset + 6],
                        .confidence = confidence};
    }
}

RoofColours RoofColours::embedded()
{
    return RoofColours {GameData::get("data/roof-color.bin")};
}

std::optional<RoofColour> RoofColours::find(int bin) const
{
    auto found = colours.find(bin);

    if (found == colours.end())
        return {};

    return found->second;
}
} // namespace blendiny::World
