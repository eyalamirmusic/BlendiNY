#include <blendiny/Pedestrians/RecordedStride.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

using namespace nano;

namespace RecordedStrideTests
{
using namespace blendiny::Pedestrians;

using Values = eacp::Array<float, numStrideChannels>;

float largestDifference(const StrideMoment& moment, const Values& expected)
{
    auto largest = 0.f;

    for (auto channel = 0; channel < numStrideChannels; ++channel)
        largest =
            std::max(largest, std::abs(moment.values[channel] - expected[channel]));

    return largest;
}

bool isRefused(const std::string& table)
{
    try
    {
        RecordedStride {table};
    }
    catch (const std::runtime_error&)
    {
        return true;
    }

    return false;
}

auto tNeutralChannels = test("RecordedStride/neutralChannelsAreBlendis") = []
{
    // Rounded to four decimals.
    constexpr auto rounding = 0.000051f;

    const auto& stride = RecordedStride::embedded();
    const auto atContact = Values {0.0180f,
                                   -0.0096f,
                                   0.0461f,
                                   0.0042f,
                                   -0.0314f,
                                   0.0253f,
                                   0.0124f,
                                   -0.0035f,
                                   0.0526f,
                                   0.0565f,
                                   -0.0122f,
                                   0.0672f,
                                   0.0410f,
                                   0.2333f,
                                   0.1391f,
                                   -0.3215f,
                                   0.0916f};
    const auto aQuarterLater = Values {-0.0271f,
                                       0.0090f,
                                       0.0528f,
                                       0.0026f,
                                       0.0544f,
                                       0.0102f,
                                       -0.0110f,
                                       -0.0037f,
                                       -0.0694f,
                                       0.0993f,
                                       -0.1846f,
                                       0.0934f,
                                       -0.1541f,
                                       -0.0046f,
                                       0.1204f,
                                       -0.0249f,
                                       0.1929f};

    check(largestDifference(stride.at(RecordedWalk::Neutral, 0.f), atContact)
          < rounding);
    check(largestDifference(stride.at(RecordedWalk::Neutral, 0.25f), aQuarterLater)
          < rounding);
};

auto tOtherWalks = test("RecordedStride/otherWalksAreInTheirPlaces") = []
{
    const auto& stride = RecordedStride::embedded();

    // The sums of the constant and the cosine terms of each last curve.
    auto kneeAtContact = [&](RecordedWalk walk)
    { return stride.at(walk, 0.f)[StrideChannel::KneeBend]; };

    check(std::abs(kneeAtContact(RecordedWalk::Rushed) - 0.2248f) < 1e-5f);
    check(std::abs(kneeAtContact(RecordedWalk::HandsInPockets) - 0.1038f) < 1e-5f);
    check(std::abs(kneeAtContact(RecordedWalk::NeutralRun) - 0.264f) < 1e-5f);
};

auto tHurry = test("RecordedStride/hurryMixesNeutralWithRushed") = []
{
    const auto& stride = RecordedStride::embedded();
    const auto neutral = stride.at(RecordedWalk::Neutral, 0.3f);
    const auto rushed = stride.at(RecordedWalk::Rushed, 0.3f);
    auto halfway = Values {};

    for (auto channel = 0; channel < numStrideChannels; ++channel)
        halfway[channel] = 0.5f * (neutral.values[channel] + rushed.values[channel]);

    check(largestDifference(stride.inAHurry(0.f, 0.3f), neutral.values) == 0.f);
    check(largestDifference(stride.inAHurry(0.5f, 0.3f), halfway) < 1e-6f);
};

auto tBadTables = test("RecordedStride/refusesATableOfAnotherSize") = []
{
    auto table = std::string {};

    for (auto curve = 0; curve < numRecordedWalks * numStrideChannels; ++curve)
        table += "1,2,3,4,5,6,7,8,-9\n";

    check(!isRefused(table));
    check(isRefused(table + "1"));
    check(isRefused(table.substr(0, table.size() - 3)));
    check(isRefused("x" + table));
    check(isRefused(""));
};
} // namespace RecordedStrideTests
