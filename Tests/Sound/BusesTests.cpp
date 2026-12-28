#include <blendiny/Sound/ClipBank.h>
#include <blendiny/Sound/Mixer.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace nano;
using namespace blendiny::Sound;

namespace BusesTests
{
using Samples = eacp::Vector<float>;

constexpr auto deviceRate = 48000;
constexpr auto oneTimeConstant = 0.63212f;
constexpr auto limiterLatency = 288;

// Quiet enough to pass the limiter unreduced.
constexpr auto quiet = 0.1f;

struct Rendered
{
    explicit Rendered(int numSamples)
        : left(numSamples)
        , right(numSamples)
    {
    }

    void process(Mixer& mixer, int start, int count)
    {
        mixer.process({left.data() + start, count}, {right.data() + start, count});
    }

    Samples left;
    Samples right;
};

Rendered render(Mixer& mixer, int numSamples)
{
    auto output = Rendered {numSamples};
    output.process(mixer, 0, numSamples);
    return output;
}

int samplesIn(double seconds)
{
    return (int) std::lround(seconds * deviceRate);
}

ClipPtr makeClip(Samples samples)
{
    return std::make_shared<Clip>(
        Clip {.sampleRate = deviceRate, .samples = std::move(samples)});
}

ClipPtr makeConstantClip(int numSamples = 100)
{
    auto samples = Samples {};
    samples.resize(numSamples, 1.f);
    return makeClip(std::move(samples));
}

ClipPtr makeImpulseClip()
{
    return makeClip({1.f, 0.f});
}

ClipPtr makeSineClip(int frequency, int numSamples = deviceRate)
{
    auto samples = Samples {};

    for (auto index = 0; index < numSamples; ++index)
        samples.add((float) std::sin(2.0 * std::numbers::pi * frequency * index
                                     / deviceRate));

    return makeClip(std::move(samples));
}

float peakOf(const Samples& samples, int first = 0)
{
    auto peak = 0.f;

    for (auto index = first; index < samples.size(); ++index)
        peak = std::max(peak, std::abs(samples[index]));

    return peak;
}

bool isWithin(float value, float expected, float tolerance)
{
    return std::abs(value - expected) <= tolerance;
}

int firstSoundAfter(const Samples& samples, int first)
{
    for (auto index = first; index < samples.size(); ++index)
        if (std::abs(samples[index]) > 1.e-7f)
            return index;

    return -1;
}

VoiceHandle startQuietLoop(Mixer& mixer, Bus bus = Bus::Dry)
{
    return mixer.start(
        makeConstantClip(), {.gain = quiet, .pan = -1.f, .looping = true}, bus);
}

float quietLoopLevel()
{
    auto mixer = Mixer {deviceRate};
    startQuietLoop(mixer);
    return render(mixer, 1000).left.back();
}

float filterGainAt(LowPass filter, int frequency)
{
    auto sine = makeSineClip(frequency);
    auto output = Samples {};

    for (auto sample: sine->samples)
        output.add(filter.process({sample, sample}).left);

    return peakOf(output, deviceRate / 2);
}

auto tFilterResonance = test("Buses/resonanceIsTheGainAtTheCutoffInDecibels") = []
{
    auto sharp = LowPass {deviceRate, 2000.0, 1.0};
    check(isWithin(filterGainAt(sharp, 2000), 1.1220f, 0.002f));
    check(isWithin(filterGainAt(sharp, 20), 1.f, 0.002f));

    auto flat = LowPass {deviceRate, 2000.0, -3.0};
    check(isWithin(filterGainAt(flat, 2000), 0.7079f, 0.002f));
    check(filterGainAt(flat, 8000) < 0.07f);

    flat.setCutoff(8000.0);
    check(isWithin(filterGainAt(flat, 8000), 0.7079f, 0.002f));
};

Rendered renderRoomImpulse(float earlyLevel, float lateLevel)
{
    auto mixer = Mixer {deviceRate};
    mixer.glideBus(BusControl::EarlyReflection, earlyLevel);
    mixer.glideBus(BusControl::LateReflection, lateLevel);
    render(mixer, 4 * deviceRate);
    mixer.start(makeImpulseClip(), {.gain = quiet}, Bus::Room);
    return render(mixer, deviceRate);
}

float energyOf(const Samples& samples, int first, int count)
{
    auto energy = 0.f;

    for (auto index = first; index < first + count; ++index)
        energy += samples[index] * samples[index];

    return energy;
}

float sumOf(const Samples& samples, int first, int count)
{
    auto sum = 0.f;

    for (auto index = first; index < first + count; ++index)
        sum += samples[index];

    return sum;
}

auto tReflections = test("Buses/aRoomImpulseRepeatsAt41And93MsOnOppositeSides") = []
{
    constexpr auto earlyDelay = 1968;
    constexpr auto lateDelay = 4464;
    constexpr auto window = 400;

    auto early = renderRoomImpulse(0.5f, 0.f);
    check(firstSoundAfter(early.left, 0) == limiterLatency);

    auto earlyStart = firstSoundAfter(early.left, limiterLatency + 1);
    check(earlyStart == limiterLatency + earlyDelay);
    check(energyOf(early.left, earlyStart, window)
          > 4.f * energyOf(early.right, earlyStart, window));

    auto late = renderRoomImpulse(0.f, 0.5f);
    auto lateStart = firstSoundAfter(late.right, limiterLatency + 1);
    check(lateStart == limiterLatency + lateDelay);
    check(energyOf(late.right, lateStart, window)
          > 4.f * energyOf(late.left, lateStart, window));

    auto repeatRatio = [](const Samples& samples, int start, int delay)
    {
        return sumOf(samples, start + delay, window) / sumOf(samples, start, window);
    };

    check(isWithin(repeatRatio(early.left, earlyStart, earlyDelay), 0.29f, 0.001f));
    check(isWithin(repeatRatio(late.right, lateStart, lateDelay), 0.421f, 0.001f));
};

auto tOnlyRooms = test("Buses/onlyTheRoomAndTheVehicleReflect") = []
{
    auto hasEcho = [](Bus bus)
    {
        auto mixer = Mixer {deviceRate};
        mixer.glideBus(BusControl::EarlyReflection, 0.5f);
        mixer.glideBus(BusControl::StreetGain, 1.f);
        render(mixer, deviceRate);
        mixer.start(makeImpulseClip(), {}, bus);
        return peakOf(render(mixer, 4000).left, limiterLatency + 1960) > 1.e-3f;
    };

    check(hasEcho(Bus::Room));
    check(hasEcho(Bus::Vehicle));
    check(!hasEcho(Bus::Dry));
    check(!hasEcho(Bus::Street));
    check(!hasEcho(Bus::Direct));
};

float limitedLevel(Limiter& limiter, float level, int numSamples)
{
    auto output = StereoSample {};

    for (auto index = 0; index < numSamples; ++index)
        output = limiter.process({level, -level});

    check(output.right == -output.left);
    return output.left;
}

float inDecibels(float gain)
{
    return 20.f * std::log10(gain);
}

auto tLimiterCurve = test("Buses/theLimiterFollowsItsCurve") = []
{
    constexpr auto makeUp = 3.675f;
    auto outputDecibels = [](float inputDecibels)
    {
        auto limiter = Limiter {deviceRate};
        auto level = std::pow(10.f, inputDecibels / 20.f);
        return inDecibels(limitedLevel(limiter, level, deviceRate));
    };

    check(isWithin(outputDecibels(-30.f), -30.f + makeUp, 0.01f));
    check(isWithin(outputDecibels(-9.f), -9.f + makeUp, 0.01f));
    check(isWithin(outputDecibels(-5.f), -6.75f + makeUp, 0.01f));
    check(isWithin(outputDecibels(3.f), -5.75f + makeUp, 0.01f));
    check(isWithin(outputDecibels(19.f), -3.75f + makeUp, 0.01f));
    check(isWithin(outputDecibels(40.f), 1.06f, 0.01f));
};

auto tLimiterTimes =
    test("Buses/theLimiterIsDownBeforeAPeakAndReleases10dBIn142Ms") = []
{
    constexpr auto fullScaleReduction = 6.125f;
    auto limiter = Limiter {deviceRate};
    auto unreduced = inDecibels(limitedLevel(limiter, 0.01f, 1000));

    auto halfWay = inDecibels(limitedLevel(limiter, 1.f, limiterLatency / 2));
    check(isWithin(halfWay, unreduced - 0.5f * fullScaleReduction, 0.01f));

    auto peak = inDecibels(limitedLevel(limiter, 1.f, limiterLatency / 2 + 1));
    check(isWithin(peak, unreduced + 40.f - fullScaleReduction, 0.01f));

    limitedLevel(limiter, 0.01f, limiterLatency);
    auto releasing =
        inDecibels(limitedLevel(limiter, 0.01f, samplesIn(0.142 * 0.3)));
    check(isWithin(releasing, unreduced - fullScaleReduction + 3.f, 0.01f));

    auto released = inDecibels(limitedLevel(limiter, 0.01f, samplesIn(0.06)));
    check(isWithin(released, unreduced, 0.001f));
};

float peakOfLoudHits(const ClipPtr& clip, Bus bus)
{
    auto mixer = Mixer {deviceRate};
    mixer.glideBus(BusControl::StreetGain, 1.f);
    mixer.glideBus(BusControl::EarlyReflection, 0.6f);
    mixer.glideBus(BusControl::LateReflection, 0.6f);
    render(mixer, deviceRate);

    for (auto index = 0; index < Mixer::maxOneShots; ++index)
        check(mixer.start(clip, {.gain = 1.1f}, bus).isValid());

    auto output = render(mixer, deviceRate);
    return std::max(peakOf(output.left), peakOf(output.right));
}

auto tLoudHits = test("Buses/24LoudHitsNeverClip") = []
{
    auto bank = std::make_shared<CityClips>(makeCityClips());

    for (auto bus: {Bus::Dry, Bus::Room, Bus::Street, Bus::Vehicle})
    {
        for (const auto* clip: {&bank->chime, &bank->rush, &bank->engine})
        {
            auto peak = peakOfLoudHits({bank, clip}, bus);
            check(peak > 0.3f);
            check(peak < 1.f);
        }

        check(peakOfLoudHits(makeConstantClip(deviceRate), bus) < 1.f);
        check(peakOfLoudHits(makeSineClip(60), bus) < 1.f);
    }
};

auto tMaster = test("Buses/quietSoundsPassTheMasterMakeUpAndOutput") = []
{
    auto expected = quiet * 0.68f * 1.5266f * 0.876f;
    check(isWithin(quietLoopLevel(), expected, 0.0001f));
};

auto tStreetGain = test("Buses/theStreetGainCovers63PercentIn124Milliseconds") = []
{
    auto mixer = Mixer {deviceRate};
    startQuietLoop(mixer, Bus::Street);
    check(peakOf(render(mixer, 1000).left) == 0.f);
    mixer.glideBus(BusControl::StreetGain, 1.f);

    auto numSamples = samplesIn(0.124) + limiterLatency;
    auto level = render(mixer, numSamples).left.back() / quietLoopLevel();
    check(isWithin(level, oneTimeConstant, 0.002f));
};

auto tCutoffs = test("Buses/theCutoffsGlideToTheirTargets") = []
{
    auto levelWithCutoff = [](Bus bus, BusControl control, float cutoff)
    {
        auto mixer = Mixer {deviceRate};
        mixer.glideBus(BusControl::StreetGain, 1.f);
        mixer.glideBus(control, cutoff);
        mixer.start(
            makeSineClip(1000), {.gain = quiet, .pan = -1.f, .looping = true}, bus);

        auto output = render(mixer, 3 * deviceRate);
        return peakOf(output.left, 2 * deviceRate) / quietLoopLevel();
    };

    check(isWithin(levelWithCutoff(Bus::Street, BusControl::StreetCutoff, 1000.f),
                   1.122f,
                   0.005f));
    check(isWithin(levelWithCutoff(Bus::Vehicle, BusControl::VehicleCutoff, 1000.f),
                   0.708f,
                   0.005f));
    check(levelWithCutoff(Bus::Street, BusControl::StreetCutoff, 376.f) < 0.2f);
};

auto tVolume = test("Buses/theCityVolumeLeavesDirectSoundsAlone") = []
{
    auto mixer = Mixer {deviceRate};
    startQuietLoop(mixer);
    mixer.glideBus(BusControl::CityVolume, 0.f);
    render(mixer, deviceRate);
    check(peakOf(render(mixer, 100).left) == 0.f);

    startQuietLoop(mixer, Bus::Direct);
    check(isWithin(render(mixer, 1).left[0], quiet, 1.e-6f));
};

auto tHoldGain = test("Buses/aHoldTurnsTheCityDownAndCutsOneShotsAfter117Ms") = []
{
    auto mixer = Mixer {deviceRate};
    auto level = quietLoopLevel();
    auto hit = mixer.start(
        makeConstantClip(deviceRate), {.gain = quiet, .pan = -1.f}, Bus::Dry);
    render(mixer, 1000);
    check(mixer.setHeld(true));
    check(!mixer.isPlaying(hit));

    auto output = render(mixer, deviceRate);
    auto expected = 0.294f + 0.706f * (1.f - oneTimeConstant);
    auto index = samplesIn(0.068) - 1 + limiterLatency;
    check(isWithin(output.left[index] / level, expected, 0.001f));

    auto end = samplesIn(0.117) + limiterLatency;
    check(output.left[end - 1] > 0.f);
    check(peakOf(output.left, end) == 0.f);
};

auto tHoldLoops = test("Buses/aHoldFadesLoopsUntilTheyGetNewTargets") = []
{
    auto mixer = Mixer {deviceRate};
    auto level = quietLoopLevel();
    auto loop = startQuietLoop(mixer);
    auto playing = VoiceTargets {.gain = quiet};
    mixer.setTargets(loop, playing);
    render(mixer, 1000);
    mixer.setHeld(true);

    auto output = render(mixer, deviceRate);
    auto index = samplesIn(0.038);
    auto bed = 0.294f + 0.706f * std::exp(-0.038f / 0.068f);
    check(isWithin(output.left[index - 1 + limiterLatency] / level,
                   bed * (1.f - oneTimeConstant),
                   0.001f));
    check(peakOf(render(mixer, 100).left) == 0.f);

    check(mixer.setHeld(false));
    render(mixer, 2 * deviceRate);
    check(peakOf(render(mixer, 100).left) == 0.f);

    check(mixer.isPlaying(loop));
    check(mixer.setTargets(loop, playing));
    render(mixer, 2 * deviceRate);
    check(isWithin(render(mixer, 1).left[0], level, 0.0001f));
};

auto tResume = test("Buses/theCityReturnsFromAHoldIn160Milliseconds") = []
{
    auto mixer = Mixer {deviceRate};
    mixer.setHeld(true);
    render(mixer, 2 * deviceRate);
    startQuietLoop(mixer);
    render(mixer, 1000);
    mixer.setHeld(false);

    auto output = render(mixer, samplesIn(0.16) + limiterLatency);
    auto expected = 0.294f + 0.706f * oneTimeConstant;
    check(isWithin(output.left.back() / quietLoopLevel(), expected, 0.001f));
};

auto tMute = test("Buses/aMuteFadesInAStraightLineFor22Milliseconds") = []
{
    auto mixer = Mixer {deviceRate};
    auto level = quietLoopLevel();
    auto hit = mixer.start(
        makeConstantClip(deviceRate), {.gain = quiet, .pan = -1.f}, Bus::Dry);
    render(mixer, 1000);
    check(mixer.setMuted(true));
    check(!mixer.isPlaying(hit));

    auto output = render(mixer, deviceRate);
    auto fade = samplesIn(0.022);
    check(
        isWithin(output.left[fade / 2 - 1 + limiterLatency] / level, 0.5f, 0.001f));
    check(output.left[fade - 2 + limiterLatency] > 0.f);
    check(peakOf(output.left, fade - 1 + limiterLatency) == 0.f);
};

auto tMuteOneShots = test("Buses/aMuteFreesOneShotsAfter26Milliseconds") = []
{
    auto mixer = Mixer {deviceRate};
    auto clip = makeConstantClip(deviceRate);

    for (auto index = 0; index < Mixer::maxOneShots; ++index)
        mixer.start(clip, {}, Bus::Dry);

    render(mixer, 10);
    mixer.setMuted(true);
    render(mixer, samplesIn(0.026) - 1);
    check(!mixer.start(clip).isValid());
    render(mixer, 1);
    check(mixer.start(clip).isValid());
};

auto tMutedStarts = test("Buses/whileMutedOnlyDirectOneShotsStart") = []
{
    auto mixer = Mixer {deviceRate};
    mixer.setMuted(true);
    render(mixer, deviceRate);

    check(!mixer.start(makeConstantClip(), {}, Bus::Room).isValid());
    check(mixer.start(makeConstantClip(), {}, Bus::Direct).isValid());
    check(peakOf(render(mixer, 100).left) > 0.5f);

    mixer.setMuted(false);
    check(mixer.start(makeConstantClip(), {}, Bus::Room).isValid());
};

auto tSleep = test("Buses/theCityStandsStillFrom49MillisecondsAfterAMute") = []
{
    auto numSamplesPlayed = [](int numSamplesMuted)
    {
        constexpr auto clipLength = 10000;
        auto mixer = Mixer {deviceRate};
        auto loop =
            mixer.start(makeConstantClip(clipLength),
                        {.looping = true, .durationSeconds = 10000.f / deviceRate},
                        Bus::Dry);
        mixer.setMuted(true);
        render(mixer, numSamplesMuted);
        mixer.setMuted(false);

        for (auto count = 0; count < clipLength; ++count)
        {
            if (!mixer.isPlaying(loop))
                return clipLength - count;

            render(mixer, 1);
        }

        return 0;
    };

    check(numSamplesPlayed(1000) == 1000);
    check(numSamplesPlayed(2352) == 2352);
    check(numSamplesPlayed(2353) == 2352);
    check(numSamplesPlayed(9000) == 2352);
};

auto tStopAsleep = test("Buses/aStopWhileAsleepFreesTheLoopAtOnce") = []
{
    auto mixer = Mixer {deviceRate};
    auto clip = makeConstantClip();
    auto loops = eacp::Vector<VoiceHandle> {};

    for (auto index = 0; index < Mixer::maxLoops; ++index)
        loops.add(mixer.start(clip, {.looping = true}, Bus::Street));

    mixer.setMuted(true);
    render(mixer, deviceRate);
    check(!mixer.start(clip, {.looping = true}).isValid());
    mixer.stop(loops[3], 1.f);
    render(mixer, 1);
    check(mixer.start(clip, {.looping = true}).isValid());
};

auto tUnmute = test("Buses/anUnmuteRisesInAStraightLineFor168Milliseconds") = []
{
    auto mixer = Mixer {deviceRate};
    auto level = quietLoopLevel();
    mixer.setMuted(true);
    render(mixer, deviceRate);
    startQuietLoop(mixer);
    mixer.setMuted(false);

    auto output = render(mixer, deviceRate);
    auto rise = samplesIn(0.168);
    check(
        isWithin(output.left[rise / 2 - 1 + limiterLatency] / level, 0.5f, 0.001f));
    check(isWithin(output.left[rise + limiterLatency] / level, 1.f, 0.001f));
};

auto tReflectionReturn = test("Buses/reflectionsReturn162MsAfterAnUnmute") = []
{
    auto renderUnmuted = [](float reflectionLevel)
    {
        auto mixer = Mixer {deviceRate};
        mixer.glideBus(BusControl::EarlyReflection, reflectionLevel);
        render(mixer, 4 * deviceRate);
        mixer.setMuted(true);
        render(mixer, deviceRate);
        startQuietLoop(mixer, Bus::Room);
        mixer.setMuted(false);
        return render(mixer, 4 * deviceRate);
    };

    auto dry = renderUnmuted(0.f);
    auto wet = renderUnmuted(0.5f);
    auto reflectionAt = [&](double seconds)
    {
        auto index = samplesIn(seconds) - 1 + limiterLatency;
        return wet.left[index] - dry.left[index];
    };

    check(reflectionAt(0.162) == 0.f);
    check(reflectionAt(0.17) > 0.f);
    check(isWithin(
        reflectionAt(0.162 + 0.138) / reflectionAt(3.9), oneTimeConstant, 0.005f));
};

auto tStopOneShots = test("Buses/stoppingTheOneShotsLeavesLoopsAndDirectSounds") = []
{
    auto mixer = Mixer {deviceRate};
    auto clip = makeConstantClip(deviceRate);
    auto hit = mixer.start(clip, {}, Bus::Dry);
    auto delayed = mixer.start(clip, {.delaySeconds = 0.1f}, Bus::Vehicle);
    auto click = mixer.start(clip, {.gain = quiet, .pan = 1.f});
    auto loop = startQuietLoop(mixer);
    render(mixer, 100);

    mixer.stopCityOneShots();
    check(!mixer.isPlaying(hit));
    check(!mixer.isPlaying(delayed));
    check(mixer.isPlaying(click));
    check(mixer.isPlaying(loop));

    render(mixer, 2 * deviceRate / 5);
    auto output = render(mixer, 1);
    check(isWithin(output.left[0], quietLoopLevel(), 0.0001f));
    check(isWithin(output.right[0], quiet, 0.0001f));
};

auto tFullQueue = test("Buses/aFullQueueRefusesAndCanBeAskedAgain") = []
{
    auto mixer = Mixer {deviceRate};
    auto hit = mixer.start(makeConstantClip(deviceRate), {}, Bus::Dry);

    for (auto target = 1.f; mixer.glideBus(BusControl::StreetCutoff, target);
         target += 1.f)
    {
    }

    check(!mixer.setHeld(true));
    check(!mixer.setMuted(true));
    check(mixer.isPlaying(hit));

    render(mixer, 1);
    check(mixer.setHeld(true));
    check(mixer.setMuted(true));
    check(!mixer.isPlaying(hit));
};

auto tRepeats = test("Buses/unchangedStateTakesNoRoomInTheQueue") = []
{
    auto mixer = Mixer {deviceRate};

    for (auto count = 0; count < 5000; ++count)
    {
        check(mixer.glideBus(BusControl::StreetGain, 0.5f));
        check(mixer.setHeld(true));
        check(mixer.setMuted(true));
    }
};

Rendered renderInBlocks(int blockSize)
{
    constexpr auto changeInterval = 960;
    constexpr auto numChanges = 48;
    auto clip = makeSineClip(313, 5000);
    auto output = Rendered {changeInterval * numChanges};
    auto mixer = Mixer {44100};
    auto loops = eacp::Vector<VoiceHandle> {};

    for (auto bus: {Bus::Dry, Bus::Room, Bus::Street, Bus::Vehicle, Bus::Direct})
        loops.add(mixer.start(clip, {.gain = 0.f, .looping = true}, bus));

    for (auto start = 0; start < output.left.size(); start += blockSize)
    {
        if (start % changeInterval == 0)
        {
            auto change = start / changeInterval;

            for (auto loop: loops)
                mixer.setTargets(loop,
                                 {.gain = 0.4f * (float) (change % 3),
                                  .pan = 0.4f * (float) (change % 4 - 2)});

            mixer.glideBus(BusControl::StreetGain, 0.5f * (float) (change % 3));
            mixer.glideBus(BusControl::StreetCutoff, 400.f * (float) (change % 5));
            mixer.glideBus(BusControl::VehicleCutoff, 900.f * (float) (change % 7));
            mixer.glideBus(BusControl::EarlyReflection, 0.2f * (float) (change % 4));
            mixer.glideBus(BusControl::LateReflection, 0.2f * (float) (change % 3));
            mixer.setHeld(change >= 10 && change < 18);
            mixer.setMuted(change >= 25 && change < 33);
            mixer.start(clip, {.gain = 0.8f, .delaySeconds = 0.0123f}, Bus::Room);
        }

        output.process(mixer, start, blockSize);
    }

    return output;
}

auto tBlocks = test("Buses/theBlockSizeDoesNotChangeTheOutput") = []
{
    auto expected = renderInBlocks(960);
    check(peakOf(expected.left) > 0.1f);

    for (auto blockSize: {1, 64, 480})
    {
        auto output = renderInBlocks(blockSize);
        check(std::ranges::equal(output.left, expected.left));
        check(std::ranges::equal(output.right, expected.right));
    }
};
} // namespace BusesTests
