#include <blendiny/Sound/Voice.h>

#include <eacp/Core/Maths/Constants.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <limits>

using namespace nano;
using namespace blendiny::Sound;

namespace VoiceTests
{
using eacp::Maths::nearlyEqual;
using Samples = eacp::Vector<float>;

constexpr auto deviceRate = 48000;

struct Stereo
{
    explicit Stereo(int numSamples)
        : left(numSamples)
        , right(numSamples)
    {
    }

    void add(Voice& voice, int start, int count)
    {
        voice.addTo({left.data() + start, count}, {right.data() + start, count});
    }

    Samples left;
    Samples right;
};

Stereo render(Voice& voice, int numSamples)
{
    auto output = Stereo {numSamples};
    output.add(voice, 0, numSamples);
    return output;
}

Clip makeConstant(int numSamples)
{
    auto clip = Clip {};
    clip.samples.resize(numSamples, 1.f);
    return clip;
}

Clip makeSine(float frequency, int numSamples)
{
    auto clip = Clip {};

    for (auto index = 0; index < numSamples; ++index)
    {
        auto cycles = frequency * (float) index / (float) clip.sampleRate;
        clip.samples.add(std::sin(eacp::Maths::twoPi * cycles));
    }

    return clip;
}

int countRisingCrossings(const Samples& samples)
{
    auto count = 0;

    for (auto index = 1; index < samples.size(); ++index)
        if (samples[index - 1] < 0.f && samples[index] >= 0.f)
            ++count;

    return count;
}

float largestJump(const Samples& samples)
{
    auto largest = 0.f;

    for (auto index = 1; index < samples.size(); ++index)
        largest = std::max(largest, std::abs(samples[index] - samples[index - 1]));

    return largest;
}

int firstSoundingSample(const Samples& samples)
{
    for (auto index = 0; index < samples.size(); ++index)
        if (samples[index] != 0.f)
            return index;

    return samples.size();
}

float steepestSineStep(float frequency)
{
    return eacp::Maths::twoPi * frequency / (float) deviceRate;
}

Stereo renderPanned(float pan)
{
    auto clip = makeConstant(100);
    auto voice = Voice {};
    voice.start(clip, deviceRate, {.pan = pan});
    return render(voice, 10);
}

auto tCentre = test("Voice/theCentreIsMinusThreeDecibelsPerSide") = []
{
    auto output = renderPanned(0.f);
    check(nearlyEqual(output.left[5], 0.70711f));
    check(nearlyEqual(output.right[5], 0.70711f));
};

auto tSides = test("Voice/panIsEqualPowerFromSideToSide") = []
{
    auto left = renderPanned(-1.f);
    check(nearlyEqual(left.left[5], 1.f));
    check(nearlyEqual(left.right[5], 0.f));

    auto right = renderPanned(1.f);
    check(nearlyEqual(right.left[5], 0.f));
    check(nearlyEqual(right.right[5], 1.f));

    auto between = renderPanned(0.4f);
    auto power =
        between.left[5] * between.left[5] + between.right[5] * between.right[5];
    check(between.right[5] > between.left[5]);
    check(nearlyEqual(power, 1.f));
};

auto tAdds = test("Voice/addsToWhatTheBuffersHold") = []
{
    auto clip = makeConstant(100);
    auto voice = Voice {};
    voice.start(clip, deviceRate, {.gain = 0.5f, .pan = -1.f});

    auto output = Stereo {10};
    std::fill(output.left.begin(), output.left.end(), 0.25f);
    output.add(voice, 0, 10);
    check(nearlyEqual(output.left[0], 0.75f));
};

auto tResampling = test("Voice/interpolatesToTheDeviceRate") = []
{
    auto clip = Clip {.sampleRate = 24000, .samples = {0.f, 1.f, 0.5f}};
    auto voice = Voice {};
    voice.start(clip, deviceRate, {.pan = -1.f});

    auto output = render(voice, 8);
    auto expected = Samples {0.f, 0.5f, 1.f, 0.75f, 0.5f, 0.25f, 0.f, 0.f};

    for (auto index = 0; index < expected.size(); ++index)
        check(nearlyEqual(output.left[index], expected[index]));
};

auto tOneShotEnd = test("Voice/aOneShotEndsWithItsClip") = []
{
    auto clip = makeConstant(100);
    auto voice = Voice {};
    voice.start(clip, deviceRate);

    render(voice, 199);
    check(voice.isPlaying());

    render(voice, 1);
    check(!voice.isPlaying());
    check(firstSoundingSample(render(voice, 50).left) == 50);
};

auto tSpeed = test("Voice/speedTwoDoublesThePitch") = []
{
    auto clip = makeSine(400.f, 24000);
    auto countAtSpeed = [&](float speed)
    {
        auto voice = Voice {};
        voice.start(clip, deviceRate, {.speed = speed, .looping = true});
        return countRisingCrossings(render(voice, deviceRate).left);
    };

    check(std::abs(countAtSpeed(1.f) - 400) <= 1);
    check(std::abs(countAtSpeed(2.f) - 800) <= 1);
};

auto tSeam = test("Voice/aLoopHasNoClickAtItsSeam") = []
{
    constexpr auto frequency = 240.f;
    constexpr auto speed = 1.37f;
    auto clip = makeSine(frequency, 1000);
    auto voice = Voice {};
    voice.start(clip, deviceRate, {.pan = -1.f, .speed = speed, .looping = true});

    auto output = render(voice, 20000);
    check(voice.isPlaying());
    check(largestJump(output.left) <= 1.01f * steepestSineStep(frequency * speed));
    check(std::abs(countRisingCrossings(output.left) - 137) <= 1);
};

auto tShortLoop = test("Voice/aLoopShorterThanOneStepKeepsPlaying") = []
{
    auto clip = makeConstant(1);
    auto voice = Voice {};
    voice.start(clip, deviceRate, {.pan = -1.f, .speed = 9.f, .looping = true});
    check(nearlyEqual(render(voice, 100).left[99], 1.f));
};

auto tDelay = test("Voice/aDelayStartsOnTheRightSample") = []
{
    auto clip = makeConstant(1000);
    auto firstSampleAt = [&](int rate, float seconds)
    {
        auto voice = Voice {};
        voice.start(clip, rate, {.delaySeconds = seconds});
        return firstSoundingSample(render(voice, 5000).left);
    };

    check(firstSampleAt(48000, 0.f) == 0);
    check(firstSampleAt(48000, 0.066f) == 3168);
    check(firstSampleAt(44100, 0.066f) == 2911);
};

auto tOffset = test("Voice/anOffsetStartsInsideTheClip") = []
{
    auto clip = Clip {.sampleRate = 10, .samples = {0.1f, 0.2f, 0.3f, 0.4f}};
    auto firstSample = [&](float offset, bool looping)
    {
        auto voice = Voice {};
        voice.start(
            clip, 10, {.pan = -1.f, .looping = looping, .offsetSeconds = offset});
        return render(voice, 1).left[0];
    };

    check(nearlyEqual(firstSample(0.2f, false), 0.3f));
    check(nearlyEqual(firstSample(0.5f, true), 0.2f));
    check(firstSample(0.5f, false) == 0.f);
};

auto tDuration = test("Voice/aDurationIsMeasuredInTheClipsOwnTime") = []
{
    auto clip = makeConstant(1000);
    auto numSamplesPlayed = [&](float speed, bool looping, float duration)
    {
        auto voice = Voice {};
        voice.start(clip,
                    deviceRate,
                    {.speed = speed,
                     .looping = looping,
                     .offsetSeconds = 0.03125f,
                     .durationSeconds = duration});

        auto count = 0;

        for (; voice.isPlaying(); ++count)
            render(voice, 1);

        return count;
    };

    check(numSamplesPlayed(1.f, false, 0.01f) == 480);
    check(numSamplesPlayed(2.f, false, 0.01f) == 240);
    check(numSamplesPlayed(1.f, false, 1.f) == 500);
    check(numSamplesPlayed(1.f, true, 0.1f) == 4800);
    check(numSamplesPlayed(1.f, true, 0.f) == 0);
};

auto tFade = test("Voice/aFadeFallsInAStraightLineThenStops") = []
{
    auto clip = makeConstant(100);
    auto voice = Voice {};
    voice.start(clip, deviceRate, {.pan = -1.f, .looping = true});
    voice.fadeOut(0.01f);

    auto output = render(voice, 479);
    check(voice.isPlaying());
    check(nearlyEqual(output.left[0], 1.f));
    check(nearlyEqual(output.left[240], 0.5f));

    render(voice, 1);
    check(!voice.isPlaying());

    voice.start(clip, deviceRate, {.pan = -1.f, .looping = true});
    check(nearlyEqual(render(voice, 1000).left[999], 1.f));
    voice.fadeOut(0.f);
    check(!voice.isPlaying());
};

auto tNotFinite = test("Voice/valuesThatAreNotFiniteCountAsZero") = []
{
    constexpr auto notANumber = std::numeric_limits<float>::quiet_NaN();
    constexpr auto infinite = std::numeric_limits<float>::infinity();
    auto clip = makeConstant(100);
    auto voice = Voice {};
    voice.start(
        clip, deviceRate, {.pan = notANumber, .speed = infinite, .looping = true});
    check(nearlyEqual(render(voice, 10).left[9], 0.70711f));
};

auto tGlides = test("Voice/gainAndPanChangesGlideToTheirTargets") = []
{
    constexpr auto largestSmoothStep = 0.01f;
    auto clip = makeConstant(100);
    auto voice = Voice {};
    voice.start(clip, deviceRate, {.pan = -1.f, .looping = true});

    auto output = Stereo {15000};
    output.add(voice, 0, 5000);
    voice.setPan(1.f);
    output.add(voice, 5000, 5000);
    voice.setGain(0.f);
    output.add(voice, 10000, 5000);

    check(nearlyEqual(output.left[4999], 1.f));
    check(nearlyEqual(output.right[9999], 1.f));
    check(output.right[14999] == 0.f);
    check(largestJump(output.left) < largestSmoothStep);
    check(largestJump(output.right) < largestSmoothStep);
};

auto tSpeedChange = test("Voice/aSpeedChangeKeepsTheWaveContinuous") = []
{
    constexpr auto frequency = 240.f;
    auto clip = makeSine(frequency, 1000);
    auto voice = Voice {};
    voice.start(clip, deviceRate, {.pan = -1.f, .looping = true});

    auto output = Stereo {53000};
    output.add(voice, 0, 1033);
    voice.setSpeed(2.f);
    output.add(voice, 1033, 51967);

    check(largestJump(output.left) <= 1.01f * steepestSineStep(2.f * frequency));

    auto lastSecond = Samples {};

    for (auto index = 5000; index < 53000; ++index)
        lastSecond.add(output.left[index]);

    check(std::abs(countRisingCrossings(lastSecond) - 480) <= 1);
};

Stereo renderInBlocks(const Clip& clip, bool looping, int blockSize)
{
    constexpr auto changeInterval = 960;
    constexpr auto numChanges = 20;
    auto output = Stereo {changeInterval * numChanges};
    auto voice = Voice {};
    voice.start(clip,
                44100,
                {.gain = 0.8f,
                 .pan = -0.3f,
                 .speed = 1.13f,
                 .looping = looping,
                 .delaySeconds = 0.0123f});

    for (auto start = 0; start < output.left.size(); start += blockSize)
    {
        if (start % changeInterval == 0)
        {
            auto change = start / changeInterval;
            voice.setGain(0.2f + 0.3f * (float) (change % 3));
            voice.setPan(-0.9f + 0.45f * (float) (change % 5));
            voice.setSpeed(0.6f + 0.7f * (float) (change % 4));
        }

        output.add(voice, start, blockSize);
    }

    return output;
}

auto tBlocks = test("Voice/theBlockSizeDoesNotChangeTheOutput") = []
{
    auto clip = makeSine(313.f, 5000);

    for (auto looping: {false, true})
    {
        auto expected = renderInBlocks(clip, looping, 480);
        check(firstSoundingSample(expected.left) < 960);

        for (auto blockSize: {1, 64})
        {
            auto output = renderInBlocks(clip, looping, blockSize);
            check(std::ranges::equal(output.left, expected.left));
            check(std::ranges::equal(output.right, expected.right));
        }
    }
};

auto tStop = test("Voice/stoppingOrPlayingNothingIsSilent") = []
{
    auto clip = makeConstant(100);
    auto empty = Clip {};
    auto voice = Voice {};
    check(!voice.isPlaying());
    check(firstSoundingSample(render(voice, 10).left) == 10);

    voice.start(clip, deviceRate, {.looping = true});
    voice.stop();
    check(!voice.isPlaying());
    check(firstSoundingSample(render(voice, 10).left) == 10);

    voice.start(empty, deviceRate, {.looping = true});
    check(!voice.isPlaying());
};
} // namespace VoiceTests
