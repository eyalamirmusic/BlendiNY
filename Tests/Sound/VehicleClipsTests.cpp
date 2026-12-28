#include <blendiny/Sound/VehicleClips.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

using namespace nano;
using namespace blendiny;

namespace VehicleClipsTests
{
const Sound::VehicleClips& vehicleClips()
{
    static const auto clips = Sound::makeVehicleClips();
    return clips;
}

struct ExpectedClip
{
    const Sound::Clip& clip;
    int numSamples = 0;
    double thousandthSample = 0.0;
    double energy = 0.0;
};

// Computed separately from the formulas. The energy covers every layer of a
// clip, and a clip that takes too many or too few random draws makes those after
// it come out wrong.
eacp::Vector<ExpectedClip> motorLoops(const Sound::VehicleClips& clips)
{
    return {{clips.inverter, 6000, -.0756831467, 386.895830},
            {clips.gear, 6000, -.0196509231, 78.309000}};
}

eacp::Vector<ExpectedClip> normalisedClips(const Sound::VehicleClips& clips)
{
    return {{clips.doorLatch, 12096, .1307242811, 155.245520},
            {clips.doorSwing, 11352, .1667761207, 332.586944},
            {clips.doorClose, 14808, .0684091002, 172.642502},
            {clips.seatBelt, 7944, -.0009720909, 67.868964},
            {clips.relay, 2232, -.0012277457, 48.855853},
            {clips.axle, 7536, .0120106349, 142.743290},
            {clips.bumper, 9336, -.3258825243, 82.801700},
            {clips.bodywork, 16152, .7723641396, 422.558104},
            {clips.fragments, 22152, -.4087699354, 132.645322},
            {clips.setts, 24000, -.1156621799, 449.765188},
            {clips.rubber, 32880, -.2362130731, 2777.557301},
            {clips.contact, 53928, .2800695598, 2609.874793},
            {clips.scrape, 26808, .0155263543, 906.994291}};
}

eacp::Vector<const Sound::Clip*> allClips(const Sound::VehicleClips& clips)
{
    auto all = eacp::Vector<const Sound::Clip*> {};

    for (const auto& expected: motorLoops(clips))
        all.add(&expected.clip);

    for (const auto& expected: normalisedClips(clips))
        all.add(&expected.clip);

    return all;
}

double energyOf(const Sound::Clip& clip)
{
    auto energy = 0.0;

    for (auto sample: clip.samples)
        energy += (double) sample * sample;

    return energy;
}

float peakOf(const Sound::Clip& clip)
{
    auto peak = 0.f;

    for (auto sample: clip.samples)
        peak = std::max(peak, std::abs(sample));

    return peak;
}

void checkExpected(const eacp::Vector<ExpectedClip>& expected)
{
    for (const auto& [clip, numSamples, thousandthSample, energy]: expected)
    {
        check(clip.sampleRate == 24000);
        check(clip.samples.size() == numSamples);
        check(std::abs(clip.samples[1000] - thousandthSample) < 1e-6);
        check(std::abs(energyOf(clip) / energy - 1) < 1e-6);
    }
}

auto tMotorFormulas = test("VehicleClips/motorLoopsMatchTheirFormulas") = []
{ checkExpected(motorLoops(vehicleClips())); };

auto tFormulas = test("VehicleClips/clipsKeepTheirPlaceInTheRandomStream") = []
{ checkExpected(normalisedClips(vehicleClips())); };

auto tPeaks = test("VehicleClips/normalisedClipsPeakAtTheSameLevel") = []
{
    for (const auto& expected: normalisedClips(vehicleClips()))
    {
        auto peak = peakOf(expected.clip);

        check(peak <= .932f + 1e-6f);
        check(peak > .931f);
    }
};

auto tEnds = test("VehicleClips/normalisedClipsAreSilentAtBothEnds") = []
{
    for (const auto& expected: normalisedClips(vehicleClips()))
    {
        check(expected.clip.samples.front() == 0.f);
        check(expected.clip.samples.back() == 0.f);
    }
};

auto tMotorSeams = test("VehicleClips/motorLoopsRepeatWithoutAJump") = []
{
    for (const auto& expected: motorLoops(vehicleClips()))
    {
        const auto& samples = expected.clip.samples;
        auto largestStep = 0.f;

        for (auto i = 1; i < samples.size(); ++i)
            largestStep =
                std::max(largestStep, std::abs(samples[i] - samples[i - 1]));

        check(std::abs(samples.front() - samples.back()) <= largestStep);
    }
};

auto tSeedRestored = test("VehicleClips/axleRepeatsTheNoiseOfTheDoorLatch") = []
{
    constexpr auto energyFromTheRememberedSeed = 142.743290;
    constexpr auto energyIfTheRelaysNoiseWentOn = 104.185985;

    auto energy = energyOf(vehicleClips().axle);

    check(std::abs(energy - energyFromTheRememberedSeed) < 1e-3);
    check(std::abs(energy - energyIfTheRelaysNoiseWentOn) > 1);
};

auto tRebuilt = test("VehicleClips/twoBuildsAreIdentical") = []
{
    auto rebuilt = Sound::makeVehicleClips();
    auto first = allClips(vehicleClips());
    auto second = allClips(rebuilt);

    for (auto i = 0; i < first.size(); ++i)
        check(first[i]->samples == second[i]->samples);
};

auto tSize = test("VehicleClips/takeAboutOneMegabyte") = []
{
    auto numSamples = 0;

    for (auto clip: allClips(vehicleClips()))
        numSamples += clip->samples.size();

    check(numSamples == 253224);
    check(numSamples * sizeof(float) < 1'050'000);
};
} // namespace VehicleClipsTests
