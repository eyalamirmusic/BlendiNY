// Ported from Manhattan's parts/walkers.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "RecordedStride.h"

#include <blendiny/GameData/GameData.h>

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <stdexcept>

namespace blendiny::Pedestrians
{
namespace
{
class StrideTableReader
{
public:
    explicit StrideTableReader(std::string_view tableToRead)
        : rest(tableToRead)
    {
    }

    float readNumber()
    {
        skipSeparators();

        auto number = 0;
        const auto* end = rest.data() + rest.size();
        const auto [next, error] = std::from_chars(rest.data(), end, number);

        if (error != std::errc {})
            throw std::runtime_error("the table of strides is not only numbers");

        rest.remove_prefix((std::size_t) (next - rest.data()));
        return (float) number;
    }

    bool isAtEnd()
    {
        skipSeparators();
        return rest.empty();
    }

private:
    void skipSeparators()
    {
        rest.remove_prefix(std::min(rest.find_first_not_of(",\r\n"), rest.size()));
    }

    std::string_view rest;
};
} // namespace

const RecordedStride& RecordedStride::embedded()
{
    static const auto stride = []
    {
        const auto text = GameData::get("parts/stride-curves.csv");
        return RecordedStride {
            {(const char*) text.data(), (std::size_t) text.size()}};
    }();

    return stride;
}

RecordedStride::RecordedStride(std::string_view table)
{
    constexpr auto unit = 1e-4f;
    auto reader = StrideTableReader {table};

    for (auto& curves: walks)
        for (auto& curve: curves)
            for (auto& term: curve)
                term = unit * reader.readNumber();

    if (!reader.isAtEnd())
        throw std::runtime_error("the table of strides is too long");
}

RecordedStride::Terms RecordedStride::termsAt(float gait)
{
    const auto angle = eacp::Maths::twoPi * gait;
    const auto cosine = std::cos(angle);
    const auto sine = std::sin(angle);

    auto terms = Terms {};
    terms[0] = 1.f;
    terms[1] = cosine;
    terms[2] = sine;

    for (auto harmonic = 2; harmonic <= numHarmonics; ++harmonic)
    {
        const auto before = 2 * harmonic - 3;
        terms[before + 2] = terms[before] * cosine - terms[before + 1] * sine;
        terms[before + 3] = terms[before + 1] * cosine + terms[before] * sine;
    }

    return terms;
}

StrideMoment RecordedStride::sumOf(RecordedWalk walk, const Terms& terms) const
{
    const auto& curves = walks[(int) walk];
    auto moment = StrideMoment {};

    for (auto channel = 0; channel < numStrideChannels; ++channel)
        for (auto term = 0; term < numTerms; ++term)
            moment.values[channel] += terms[term] * curves[channel][term];

    return moment;
}

StrideMoment RecordedStride::at(RecordedWalk walk, float gait) const
{
    return sumOf(walk, termsAt(gait));
}

StrideMoment RecordedStride::inAHurry(float hurry, float gait) const
{
    const auto terms = termsAt(gait);
    const auto rushed = sumOf(RecordedWalk::Rushed, terms);
    auto moment = sumOf(RecordedWalk::Neutral, terms);

    for (auto channel = 0; channel < numStrideChannels; ++channel)
        moment.values[channel] +=
            hurry * (rushed.values[channel] - moment.values[channel]);

    return moment;
}
} // namespace blendiny::Pedestrians
