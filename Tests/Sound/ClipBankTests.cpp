#include <blendiny/Sound/ClipBank.h>
#include <blendiny/Sound/ClipTools.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace nano;
using namespace blendiny;

namespace ClipBankTests
{
using Samples = eacp::Vector<float>;

const Sound::CityClips& cityClips()
{
    static const auto clips = Sound::makeCityClips();
    return clips;
}

bool isWithin(double value, double expected, double tolerance)
{
    return std::abs(value - expected) <= tolerance;
}

// The amplitude of one sine partial, by Goertzel's algorithm.
double amplitudeAt(const Sound::Clip& clip, double hz)
{
    auto angle = 2.0 * std::numbers::pi * hz / clip.sampleRate;
    auto feedback = 2.0 * std::cos(angle);
    auto previous = 0.0;
    auto beforePrevious = 0.0;

    for (auto sample: clip.samples)
    {
        auto current = sample + feedback * previous - beforePrevious;
        beforePrevious = previous;
        previous = current;
    }

    auto power = previous * previous + beforePrevious * beforePrevious
                 - feedback * previous * beforePrevious;

    return 2.0 * std::sqrt(std::max(0.0, power)) / clip.samples.size();
}

int strongestFrequency(const Sound::Clip& clip, int stepHz)
{
    auto strongest = 0;
    auto highestAmplitude = 0.0;

    for (auto hz = stepHz; hz < clip.sampleRate / 2; hz += stepHz)
    {
        auto amplitude = amplitudeAt(clip, hz);

        if (amplitude > highestAmplitude)
        {
            highestAmplitude = amplitude;
            strongest = hz;
        }
    }

    return strongest;
}

double spectralCentre(const Sound::Clip& clip)
{
    constexpr auto stepHz = 50;
    auto weighted = 0.0;
    auto total = 0.0;

    for (auto hz = stepHz; hz < clip.sampleRate / 2; hz += stepHz)
    {
        auto amplitude = amplitudeAt(clip, hz);
        weighted += hz * amplitude * amplitude;
        total += amplitude * amplitude;
    }

    return weighted / total;
}

float peakFrom(const Samples& samples, int first)
{
    auto peak = 0.f;

    for (auto i = first; i < samples.size(); ++i)
        peak = std::max(peak, std::abs(samples[i]));

    return peak;
}

float largestStep(const Samples& samples)
{
    auto step = 0.f;

    for (auto i = 1; i < samples.size(); ++i)
        step = std::max(step, std::abs(samples[i] - samples[i - 1]));

    return step;
}

bool isFiniteAndAudible(const Sound::Clip& clip)
{
    auto isFinite = [](float sample) { return std::isfinite(sample); };

    return std::all_of(clip.samples.begin(), clip.samples.end(), isFinite)
           && peakFrom(clip.samples, 0) > .01f;
}

auto tStreamDraws = test("RandomStream/followsTheSeed") = []
{
    auto stream = Sound::RandomStream {91971};

    check(stream.white() == 3778077638u / 2147483648.0 - 1.0);
    check(stream.unit() == 1694591085u / 4294967296.0);
    check(stream.white() == 532786920u / 2147483648.0 - 1.0);
};

auto tStreamCopy = test("RandomStream/aCopyRepeatsTheSameDraws") = []
{
    auto stream = Sound::RandomStream {72173};
    stream.unit();
    auto remembered = stream;

    for (auto i = 0; i < 100; ++i)
        check(stream.white() == remembered.white());
};

struct ExpectedClip
{
    const Sound::Clip& clip;
    int numSamples = 0;
    double thousandthSample = 0.0;
};

// Samples computed separately from the formulas. All those after a clip that
// takes too many or too few random draws come out wrong.
eacp::Vector<ExpectedClip> expectedTonalClips(const Sound::CityClips& clips)
{
    return {{clips.hum, 24000, -.0204467046},
            {clips.engine, 24000, -.2450252079},
            {clips.drive, 24000, -.1004280377},
            {clips.chime, 23712, -.1730052008},
            {clips.gull, 34800, -.0001089088},
            {clips.horn, 9288, -.1637794482},
            {clips.birds[0], 7344, .0260023038},
            {clips.birds[1], 7344, .0043556854}};
}

eacp::Vector<ExpectedClip> expectedNoisyClips(const Sound::CityClips& clips)
{
    const auto& steps = clips.footsteps;
    const auto& rowing = clips.rowing;

    return {
        {steps.road, 7776, .0226294349},       {steps.concrete, 7776, .0423340191},
        {steps.stone, 7776, .0497747118},      {steps.tile, 7776, -.0777500407},
        {steps.wood, 7776, -.0091668316},      {steps.soft, 7776, -.0154544325},
        {steps.grass, 7776, .0655155460},      {steps.gravel, 7776, .0454867662},
        {steps.sand, 7776, .1140012476},       {clips.joint, 6480, -.0670136981},
        {clips.latch, 8640, -.1106554938},     {clips.air, 19920, -.1369231313},
        {clips.doors, 36240, -.0064613643},    {clips.brake, 58320, -.0001072216},
        {clips.wash, 92328, .0785892565},      {clips.cup, 6504, -.0214496383},
        {clips.tags, 6984, -.0337592300},      {clips.scuff, 10104, -.0683685847},
        {rowing[0].lock, 7896, -.0093796315},  {rowing[0].pull, 25464, -.3615119774},
        {rowing[0].drip, 20544, -.0652919161}, {rowing[1].lock, 7896, -.0204188339},
        {rowing[1].pull, 25464, -.2437138166}, {rowing[1].drip, 20544, -.0509994176},
        {rowing[2].lock, 7896, -.0015047089},  {rowing[2].pull, 25464, .3184188742},
        {rowing[2].drip, 20544, .1804382451},  {clips.bikeLock, 6432, -.0296125035},
        {clips.hooves[0], 5232, -.0704674376}, {clips.hooves[1], 5232, .0013218779},
        {clips.hooves[2], 5232, .0282136934},  {clips.hooves[3], 5232, -.0612443799},
        {clips.tack, 10248, -.0217984092},     {clips.spring, 10392, .0002719516}};
}

void checkExpected(const eacp::Vector<ExpectedClip>& expected)
{
    for (const auto& [clip, numSamples, thousandthSample]: expected)
    {
        check(clip.sampleRate == 24000);
        check(clip.samples.size() == numSamples);
        check(isWithin(clip.samples[1000], thousandthSample, 1e-7));
    }
}

eacp::Vector<const Sound::Clip*> allClips(const Sound::CityClips& clips)
{
    auto all = eacp::Vector<const Sound::Clip*> {
        &clips.rumble, &clips.rush, &clips.hiss, &clips.leaves, &clips.freewheel};

    for (const auto& expected: expectedTonalClips(clips))
        all.add(&expected.clip);

    for (const auto& expected: expectedNoisyClips(clips))
        all.add(&expected.clip);

    return all;
}

auto tIdentical = test("ClipBank/twoBuildsAreIdentical") = []
{
    auto rebuilt = Sound::makeCityClips();
    auto first = allClips(cityClips());
    auto second = allClips(rebuilt);

    for (auto i = 0; i < first.size(); ++i)
    {
        check(isFiniteAndAudible(*first[i]));
        check(first[i]->samples == second[i]->samples);
    }
};

auto tMemory = test("ClipBank/cityClipsTakeUnderFiveMegabytes") = []
{
    auto numSamples = 0;

    for (auto clip: allClips(cityClips()))
        numSamples += clip->samples.size();

    check(numSamples == 1169064);
    check(numSamples * sizeof(float) < 5'000'000);
};

auto tTonalExpected = test("ClipBank/tonalClipsMatchTheirFormulas") = []
{ checkExpected(expectedTonalClips(cityClips())); };

auto tNoisyExpected = test("ClipBank/noisyClipsKeepTheirPlaceInTheRandomStream") = []
{ checkExpected(expectedNoisyClips(cityClips())); };

auto tStruckEnds = test("ClipBank/struckClipsAreSilentAtBothEnds") = []
{
    for (const auto& [clip, numSamples, sample]: expectedNoisyClips(cityClips()))
    {
        check(clip.samples.front() == 0.f);
        check(clip.samples.back() == 0.f);
    }
};

// How much of a footstep's pitch is left just before the toe lands.
double ringLeftAt(const Sound::Clip& footstep, double hz)
{
    constexpr auto windowSamples = 840;

    auto windowFrom = [&footstep](int first)
    {
        auto window = Sound::Clip {};
        window.samples.resize(windowSamples);
        std::copy_n(
            footstep.samples.begin() + first, windowSamples, window.samples.begin());
        return window;
    };

    return amplitudeAt(windowFrom(windowSamples), hz)
           / amplitudeAt(windowFrom(0), hz);
}

auto tWood = test("ClipBank/woodRingsLongerThanStone") = []
{
    const auto& steps = cityClips().footsteps;
    check(ringLeftAt(steps.wood, 108) > 1.5 * ringLeftAt(steps.stone, 151));
};

auto tFreewheel = test("ClipBank/freewheelClicksThirtyTimes25MillisecondsApart") = []
{
    const auto& freewheel = cityClips().freewheel;
    const auto& samples = freewheel.samples;
    constexpr auto quietSamples = 200;

    auto onsets = eacp::Vector<int> {};
    auto silentRun = quietSamples;

    for (auto i = 0; i < samples.size(); ++i)
    {
        if (samples[i] == 0.f)
        {
            ++silentRun;
            continue;
        }

        if (silentRun >= quietSamples)
            onsets.add(i);

        silentRun = 0;
    }

    check(samples.size() == 18000);
    check(isWithin(samples[5450], -.0411526489, 1e-7));
    check(onsets.size() == 30);

    for (auto i = 1; i < onsets.size(); ++i)
        check(onsets[i] - onsets[i - 1] == freewheel.sampleRate * 25 / 1000);
};

auto tBubbleInside = test("Bubble/addsOnlyWithinItsLength") = []
{
    auto clip = Sound::makeSilence(.01);
    std::fill(clip.samples.begin(), clip.samples.end(), .5f);

    Sound::addBubble(clip, {.start = 100, .numSamples = 50, .hz = 900, .level = .2});

    for (auto i = 0; i < clip.samples.size(); ++i)
    {
        if (i <= 100 || i >= 150)
            check(clip.samples[i] == .5f);
    }

    check(clip.samples[105] > .5f);
};

auto tBubbleEnd = test("Bubble/stopsAtTheEndOfTheClip") = []
{
    auto clip = Sound::makeSilence(.01);

    Sound::addBubble(clip, {.start = 230, .numSamples = 50, .hz = 900, .level = .2});
    Sound::addBubble(clip, {.start = 240, .numSamples = 50, .hz = 900, .level = .2});
    Sound::addBubble(clip, {.start = 300, .numSamples = 50, .hz = 900, .level = .2});

    check(clip.samples.size() == 240);
    check(clip.samples[229] == 0.f);
    check(clip.samples[239] != 0.f);
};

auto tChime = test("ClipBank/chimeRingsAt784HzAndDiesAway") = []
{
    const auto& chime = cityClips().chime;
    auto lastTenMilliseconds = chime.samples.size() - chime.sampleRate / 100;

    check(chime.sampleRate == 24000);
    check(chime.samples.size() == 23712);
    check(isWithin(strongestFrequency(chime, 2), 784, 5));
    check(peakFrom(chime.samples, lastTenMilliseconds)
          < .01f * peakFrom(chime.samples, 0));
    check(chime.samples.back() == 0.f);
};

auto tBedEnds = test("ClipBank/bedsAreSilentAtBothEnds") = []
{
    const auto& clips = cityClips();

    for (auto bed: {&clips.rumble, &clips.rush, &clips.hiss, &clips.leaves})
    {
        check(bed->samples.size() == 117840);
        check(bed->samples.front() == 0.f);
        check(bed->samples.back() == 0.f);
    }
};

auto tBedColours = test("ClipBank/bedsRiseFromRumbleToRushToHiss") = []
{
    const auto& clips = cityClips();
    auto rush = spectralCentre(clips.rush);

    check(spectralCentre(clips.rumble) < rush);
    check(rush < spectralCentre(clips.hiss));
};

// Computed separately from the formulas. They move if anything draws from the
// random stream before the beds.
auto tBedSamples = test("ClipBank/bedsKeepTheirPlaceInTheRandomStream") = []
{
    const auto& clips = cityClips();

    check(isWithin(clips.rumble.samples[5000], -.0379063756, 1e-7));
    check(isWithin(clips.rush.samples[5000], .0127111733, 1e-7));
    check(isWithin(clips.hiss.samples[5000], -.0173168444, 1e-7));
    check(isWithin(clips.leaves.samples[5000], .0045705818, 1e-7));
};

auto tTonalPartials = test("ClipBank/tonalLoopsHaveTheirPartials") = []
{
    const auto& clips = cityClips();

    check(isWithin(amplitudeAt(clips.hum, 60), .214, 1e-4));
    check(isWithin(amplitudeAt(clips.hum, 119), .079, 1e-4));
    check(isWithin(amplitudeAt(clips.hum, 120), .155, 1e-4));
    check(isWithin(amplitudeAt(clips.hum, 240), .048, 1e-4));

    check(isWithin(amplitudeAt(clips.drive, 118), .123, 1e-4));
    check(isWithin(amplitudeAt(clips.drive, 180), .089, 1e-4));
    check(isWithin(amplitudeAt(clips.drive, 237), .047, 1e-4));
    check(isWithin(amplitudeAt(clips.drive, 479), .022, 1e-4));

    check(strongestFrequency(clips.engine, 1) == 43);
};

auto tTonalSeams = test("ClipBank/tonalLoopsRepeatWithoutAJump") = []
{
    const auto& clips = cityClips();

    for (auto loop: {&clips.hum, &clips.engine, &clips.drive})
    {
        const auto& samples = loop->samples;

        check(samples.size() == loop->sampleRate);
        check(std::abs(samples.front() - samples.back()) <= largestStep(samples));
    }
};
} // namespace ClipBankTests
