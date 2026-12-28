#pragma once

#include <eacp/Core/Utils/Containers.h>

#include <string_view>

namespace blendiny::Pedestrians
{
// In the table's order.
enum class RecordedWalk
{
    Neutral,
    Rushed,
    HandsInPockets,
    NeutralRun
};

constexpr auto numRecordedWalks = 4;

// Lengths in metres and angles in radians, for a person at scale 1. Those from
// UpperArmPitch on are of the limbs on one side.
enum class StrideChannel
{
    HipsSideways,
    HipsUp,
    HipsYaw,
    HipsRoll,
    ChestYaw,
    ChestRoll,
    BackPitch,
    HeadPitch,
    UpperArmPitch,
    UpperArmOutwards,
    ForearmPitch,
    ForearmOutwards,
    PalmPitch,

    // Ahead of the body, in strides.
    FootReach,

    AnkleHeight,
    ShoePitch,
    KneeBend
};

constexpr auto numStrideChannels = 17;

struct StrideMoment
{
    float operator[](StrideChannel channel) const { return values[(int) channel]; }

    eacp::Array<float, numStrideChannels> values;
};

// How people of the 100STYLE dataset by Ian Mason move through a stride, as averaged
// and fitted with four harmonics by Blendi. See THIRD_PARTY.md.
class RecordedStride
{
public:
    static const RecordedStride& embedded();

    // Throws std::runtime_error unless the text has nine whole numbers per curve.
    explicit RecordedStride(std::string_view table);

    // The body and the right limbs at this part of the walk cycle. The left limbs
    // are half a cycle later.
    StrideMoment at(RecordedWalk walk, float gait) const;

    // The same for a walk between the neutral one, at 0, and the rushed one, at 1.
    StrideMoment inAHurry(float hurry, float gait) const;

private:
    static constexpr auto numHarmonics = 4;
    static constexpr auto numTerms = 1 + 2 * numHarmonics;

    using Terms = eacp::Array<float, numTerms>;
    using Curves = eacp::Array<Terms, numStrideChannels>;

    static Terms termsAt(float gait);
    StrideMoment sumOf(RecordedWalk walk, const Terms& terms) const;

    eacp::Array<Curves, numRecordedWalks> walks;
};
} // namespace blendiny::Pedestrians
