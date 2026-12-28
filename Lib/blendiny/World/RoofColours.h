#pragma once

#include <blendiny/GameData/GameData.h>

#include <cstdint>
#include <map>
#include <optional>

namespace blendiny::World
{
// As surveyed from the air: sRGB-encoded, before any correction.
struct RoofColour
{
    bool operator==(const RoofColour&) const = default;

    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;

    // From RoofColours::lowestUsableConfidence to 31.
    int confidence = 0;
};

class RoofColours
{
public:
    static constexpr auto lowestUsableConfidence = 10;

    // Throws std::runtime_error unless this is a whole roof-color.bin.
    explicit RoofColours(GameData::Bytes survey);

    static RoofColours embedded();

    // Empty when the building is not in the survey, or its entry is unusable.
    std::optional<RoofColour> find(int bin) const;

    // Counts only usable entries.
    int size() const { return (int) colours.size(); }

private:
    std::map<int, RoofColour> colours;
};
} // namespace blendiny::World
