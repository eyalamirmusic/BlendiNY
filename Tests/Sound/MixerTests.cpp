#include <blendiny/Sound/Mixer.h>

#include <eacp/Core/Maths/Constants.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <new>
#include <thread>

using namespace nano;
using namespace blendiny::Sound;

namespace MixerTests
{
std::atomic<bool> isCountingHeapCalls {false};
std::atomic<int> numHeapCalls {0};

void countHeapCall() noexcept
{
    if (isCountingHeapCalls.load(std::memory_order_relaxed))
        numHeapCalls.fetch_add(1, std::memory_order_relaxed);
}

void release(void* memory) noexcept
{
    countHeapCall();
    std::free(memory);
}
} // namespace MixerTests

void* operator new(std::size_t size)
{
    MixerTests::countHeapCall();

    if (auto* memory = std::malloc(size == 0 ? 1 : size))
        return memory;

    throw std::bad_alloc {};
}

void* operator new[](std::size_t size)
{
    return operator new(size);
}

void operator delete(void* memory) noexcept
{
    MixerTests::release(memory);
}

void operator delete[](void* memory) noexcept
{
    MixerTests::release(memory);
}

void operator delete(void* memory, std::size_t) noexcept
{
    MixerTests::release(memory);
}

void operator delete[](void* memory, std::size_t) noexcept
{
    MixerTests::release(memory);
}

namespace MixerTests
{
using eacp::Maths::nearlyEqual;
using Samples = eacp::Vector<float>;

constexpr auto deviceRate = 48000;
constexpr auto oneTimeConstant = 0.63212f;

struct HeapCallCount
{
    HeapCallCount()
    {
        numHeapCalls = 0;
        isCountingHeapCalls = true;
    }

    ~HeapCallCount() { isCountingHeapCalls = false; }

    int get() const { return numHeapCalls; }
};

struct Stereo
{
    explicit Stereo(int numSamples)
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

Stereo render(Mixer& mixer, int numSamples)
{
    auto output = Stereo {numSamples};
    output.process(mixer, 0, numSamples);
    return output;
}

ClipPtr makeConstantClip(int numSamples)
{
    auto clip = Clip {.sampleRate = deviceRate};
    clip.samples.resize(numSamples, 1.f);
    return std::make_shared<Clip>(std::move(clip));
}

ClipPtr makeRampClip(int numSamples)
{
    auto clip = Clip {.sampleRate = deviceRate};

    for (auto index = 0; index < numSamples; ++index)
        clip.samples.add((float) index);

    return std::make_shared<Clip>(std::move(clip));
}

ClipPtr makeSineClip(float frequency, int numSamples)
{
    auto clip = Clip {};

    for (auto index = 0; index < numSamples; ++index)
    {
        auto cycles = frequency * (float) index / (float) clip.sampleRate;
        clip.samples.add(std::sin(eacp::Maths::twoPi * cycles));
    }

    return std::make_shared<Clip>(std::move(clip));
}

int samplesIn(double seconds)
{
    return (int) std::lround(seconds * deviceRate);
}

bool isWithin(float value, float expected, float tolerance)
{
    return std::abs(value - expected) <= tolerance;
}

bool isSilent(const Samples& samples)
{
    return std::ranges::all_of(samples, [](float value) { return value == 0.f; });
}

float panOf(const Stereo& output, int index)
{
    auto angle = std::atan2(output.right[index], output.left[index]);
    return angle * 4.f / eacp::Maths::pi - 1.f;
}

void fillQueue(Mixer& mixer, VoiceHandle handle)
{
    for (auto gain = 1.f; mixer.setTargets(handle, {.gain = gain}); gain += 1.f)
    {
    }
}

auto tGainStep = test("Mixer/aGainStepCovers63PercentInItsTimeConstant") = []
{
    auto gainAfter = [](float timeConstant)
    {
        auto mixer = Mixer {deviceRate};
        auto voice = mixer.start(makeConstantClip(100),
                                 {.gain = 0.f, .pan = -1.f, .looping = true});
        mixer.setTargets(voice,
                         {.gain = 1.f, .gainTimeConstantSeconds = timeConstant});
        return render(mixer, samplesIn(timeConstant)).left.back();
    };

    check(isWithin(gainAfter(VoiceTargets {}.gainTimeConstantSeconds),
                   oneTimeConstant,
                   0.0001f));
    check(isWithin(gainAfter(0.038f), oneTimeConstant, 0.0001f));
    check(VoiceTargets {}.gainTimeConstantSeconds == 0.103f);
};

auto tPanStep = test("Mixer/aPanStepCovers63PercentIn87Milliseconds") = []
{
    auto mixer = Mixer {deviceRate};
    auto voice = mixer.start(makeConstantClip(100), {.pan = -1.f, .looping = true});
    mixer.setTargets(voice, {.gain = 1.f, .pan = 1.f});

    auto numSamples = samplesIn(0.087);
    auto pan = panOf(render(mixer, numSamples), numSamples - 1);
    check(isWithin(pan, 2.f * oneTimeConstant - 1.f, 0.001f));
};

auto tSpeedStep = test("Mixer/aSpeedStepCovers63PercentIn92Milliseconds") = []
{
    auto mixer = Mixer {deviceRate};
    auto voice = mixer.start(makeRampClip(20000), {.pan = -1.f, .looping = true});
    mixer.setTargets(voice, {.gain = 1.f, .speed = 2.f});

    auto numSamples = samplesIn(0.092);
    auto output = render(mixer, numSamples + 1);
    auto speed = output.left[numSamples] - output.left[numSamples - 1];
    check(isWithin(speed, 1.f + oneTimeConstant, 0.002f));
};

auto tInaudible = test("Mixer/anInaudibleTargetLeavesPanAndSpeedAlone") = []
{
    auto mixer = Mixer {deviceRate};
    auto voice = mixer.start(makeRampClip(20000), {.pan = -1.f, .looping = true});
    mixer.setTargets(voice, {.gain = 0.0001f, .pan = 1.f, .speed = 3.f});
    render(mixer, deviceRate);
    mixer.setTargets(voice, {.gain = 1.f});
    render(mixer, 2 * deviceRate);

    auto output = render(mixer, 2);
    check(nearlyEqual(output.right[1], 0.f));
    check(isWithin(output.left[1] - output.left[0], 1.f, 0.01f));

    mixer.setTargets(voice, {.gain = 0.00011f, .pan = 1.f});
    mixer.setTargets(voice, {.gain = 1.f});
    render(mixer, 2 * deviceRate);
    check(nearlyEqual(render(mixer, 1).left[0], 0.f));
};

auto tKeepsPace = test("Mixer/repeatingATargetKeepsItsPace") = []
{
    auto mixer = Mixer {deviceRate};
    auto voice = mixer.start(makeConstantClip(100), {.pan = -1.f, .looping = true});
    mixer.setTargets(voice, {.gain = 0.f, .gainTimeConstantSeconds = 0.038f});
    mixer.setTargets(voice, {.gain = 0.f});

    auto output = render(mixer, samplesIn(0.038));
    check(isWithin(output.left.back(), 1.f - oneTimeConstant, 0.0001f));
};

auto tReplaces = test("Mixer/sumsItsVoicesIntoClearedBuffers") = []
{
    auto mixer = Mixer {deviceRate};
    auto clip = makeConstantClip(100);
    auto output = Stereo {10};
    std::ranges::fill(output.left, 5.f);
    output.process(mixer, 0, 10);
    check(isSilent(output.left));

    mixer.start(clip, {.gain = 0.5f, .pan = -1.f, .looping = true});
    mixer.start(clip, {.gain = 0.25f, .pan = -1.f});
    output.process(mixer, 0, 10);
    check(nearlyEqual(output.left[9], 0.75f));
};

auto tStopFade = test("Mixer/aStopFadesAndThenFreesTheVoice") = []
{
    auto mixer = Mixer {deviceRate};
    auto voice = mixer.start(makeConstantClip(100), {.pan = -1.f, .looping = true});
    render(mixer, 100);
    mixer.stop(voice, 0.01f);
    check(!mixer.isPlaying(voice));

    auto output = render(mixer, 1000);
    check(nearlyEqual(output.left[240], 0.5f));
    check(output.left[479] > 0.f);
    check(output.left[480] == 0.f);
};

auto tBusy = test("Mixer/startingWithEveryVoiceBusyDoesNothing") = []
{
    auto mixer = Mixer {deviceRate};
    auto clip = makeConstantClip(100);

    for (auto index = 0; index < Mixer::maxOneShots; ++index)
        check(mixer.start(clip).isValid());

    check(!mixer.start(clip).isValid());

    for (auto index = 0; index < Mixer::maxLoops; ++index)
        check(mixer.start(clip, {.looping = true}).isValid());

    check(!mixer.start(clip, {.looping = true}).isValid());

    render(mixer, 99);
    check(!mixer.start(clip).isValid());
    render(mixer, 1);
    check(mixer.start(clip).isValid());
    check(!mixer.start(clip, {.looping = true}).isValid());
};

auto tNothingToPlay = test("Mixer/refusesWhatCannotBeHeard") = []
{
    auto mixer = Mixer {deviceRate};
    check(!mixer.start(nullptr).isValid());
    check(!mixer.start(makeConstantClip(10), {.gain = 0.0009f}).isValid());
    check(mixer.start(makeConstantClip(10), {.gain = 0.001f}).isValid());

    auto empty = mixer.start(makeConstantClip(0), {.looping = true});
    render(mixer, 1);
    check(!mixer.isPlaying(empty));
};

auto tFullQueue = test("Mixer/aFullQueueRefusesAllButStops") = []
{
    auto mixer = Mixer {deviceRate};
    auto clip = makeConstantClip(100);
    auto voices = eacp::Vector<VoiceHandle> {};

    for (auto index = 0; index < Mixer::maxLoops; ++index)
        voices.add(mixer.start(clip, {.looping = true}));

    fillQueue(mixer, voices[0]);
    check(!mixer.setTargets(voices[1], {.gain = 0.5f}));
    check(!mixer.start(clip).isValid());

    for (auto voice: voices)
        mixer.stop(voice);

    check(isSilent(render(mixer, 10).left));
    check(mixer.start(clip).isValid());
};

auto tDroppedTargets = test("Mixer/refusedTargetsCanBeSentAgain") = []
{
    auto mixer = Mixer {deviceRate};
    auto clip = makeConstantClip(100);
    auto filler = mixer.start(clip, {.looping = true});
    auto voice = mixer.start(clip, {.pan = -1.f, .looping = true});
    fillQueue(mixer, filler);

    auto targets = VoiceTargets {.gain = 0.f, .gainTimeConstantSeconds = 0.f};
    check(!mixer.setTargets(voice, targets));
    render(mixer, 1);
    mixer.stop(filler);
    check(mixer.setTargets(voice, targets));
    check(isSilent(render(mixer, 10).left));
};

auto tUnchanged = test("Mixer/unchangedTargetsTakeNoRoomInTheQueue") = []
{
    auto mixer = Mixer {deviceRate};
    auto voice = mixer.start(makeConstantClip(100), {.looping = true});

    for (auto count = 0; count < 5000; ++count)
        check(mixer.setTargets(voice, {.gain = 0.5f}));
};

auto tStale = test("Mixer/aStaleHandleDoesNotTouchTheNextSound") = []
{
    auto mixer = Mixer {deviceRate};
    auto clip = makeConstantClip(100);
    auto old = mixer.start(clip, {.pan = -1.f, .looping = true});
    mixer.stop(old);
    render(mixer, 1);

    auto next = mixer.start(clip, {.pan = -1.f, .looping = true});
    check(next.slot == old.slot);
    check(!mixer.isPlaying(old));
    check(!mixer.setTargets(old, {.gain = 0.f}));
    mixer.stop(old);
    render(mixer, deviceRate);
    check(mixer.isPlaying(next));
    check(nearlyEqual(render(mixer, 1).left[0], 1.f));

    check(!mixer.isPlaying({}));
    check(!mixer.setTargets({}, {}));
    mixer.stop({});
};

auto tEnded = test("Mixer/aFinishedOneShotMakesItsHandleStale") = []
{
    auto mixer = Mixer {deviceRate};
    auto voice = mixer.start(makeConstantClip(100));
    render(mixer, 99);
    check(mixer.isPlaying(voice));
    render(mixer, 1);
    check(!mixer.isPlaying(voice));
};

auto tClipLifetime = test("Mixer/aClipOutlivesItsVoice") = []
{
    auto mixer = Mixer {deviceRate};
    auto clip = makeConstantClip(100);
    auto observer = std::weak_ptr {clip};
    auto voice = mixer.start(std::move(clip), {.pan = -1.f, .looping = true});
    check(nearlyEqual(render(mixer, 1000).left[999], 1.f));

    mixer.stop(voice, 0.01f);
    mixer.start(makeConstantClip(100), {.looping = true});
    render(mixer, 479);
    check(!observer.expired());

    render(mixer, 1);
    check(!observer.expired());
    mixer.start(makeConstantClip(100), {.looping = true});
    check(observer.expired());
};

auto tHeap = test("Mixer/processingNeverTouchesTheHeap") = []
{
    auto mixer = Mixer {deviceRate};
    auto output = Stereo {512};
    auto voice = mixer.start(makeSineClip(313.f, 5000), {.looping = true});
    mixer.start(makeConstantClip(100));
    mixer.setTargets(voice, {.gain = 0.5f, .pan = 1.f, .speed = 2.f});

    auto count = HeapCallCount {};
    output.process(mixer, 0, 512);
    mixer.stop(voice, 0.005f);
    output.process(mixer, 0, 512);
    check(count.get() == 0);
    check(!mixer.isPlaying(voice));

    makeConstantClip(1);
    check(count.get() > 0);
};

auto tBusHeap = test("Mixer/processingTheBusesNeverTouchesTheHeap") = []
{
    auto mixer = Mixer {deviceRate};
    auto output = Stereo {8192};
    auto clip = makeSineClip(313.f, 5000);

    for (auto bus: {Bus::Dry, Bus::Room, Bus::Street, Bus::Vehicle})
    {
        mixer.start(clip, {.gain = 2.f, .looping = true}, bus);
        mixer.start(clip, {}, bus);
    }

    mixer.glideBus(BusControl::StreetGain, 1.f);
    mixer.glideBus(BusControl::StreetCutoff, 400.f);
    mixer.glideBus(BusControl::EarlyReflection, 0.5f);
    mixer.glideBus(BusControl::LateReflection, 0.5f);

    auto count = HeapCallCount {};
    output.process(mixer, 0, 8192);
    mixer.setHeld(true);
    output.process(mixer, 0, 8192);
    mixer.setHeld(false);
    mixer.setMuted(true);
    output.process(mixer, 0, 8192);
    mixer.setMuted(false);
    output.process(mixer, 0, 8192);
    check(count.get() == 0);
};

Stereo renderInBlocks(int blockSize)
{
    constexpr auto changeInterval = 960;
    constexpr auto numChanges = 24;
    auto loopClip = makeSineClip(313.f, 5000);
    auto hitClip = makeSineClip(700.f, 3000);
    auto output = Stereo {changeInterval * numChanges};
    auto mixer = Mixer {44100};
    auto loop = mixer.start(loopClip, {.gain = 0.f, .looping = true});

    for (auto start = 0; start < output.left.size(); start += blockSize)
    {
        if (start % changeInterval == 0)
        {
            auto change = start / changeInterval;
            mixer.setTargets(loop,
                             {.gain = 0.3f * (float) (change % 3),
                              .pan = -0.9f + 0.45f * (float) (change % 5),
                              .speed = 0.6f + 0.7f * (float) (change % 4)});

            if (change % 5 == 0)
                mixer.start(hitClip,
                            {.gain = 0.4f,
                             .pan = 0.3f,
                             .speed = 1.3f,
                             .delaySeconds = 0.0123f,
                             .durationSeconds = 0.05f});

            if (change == 16)
            {
                mixer.stop(loop, 0.0317f);
                loop = mixer.start(loopClip, {.looping = true});
            }
        }

        output.process(mixer, start, blockSize);
    }

    return output;
}

auto tBlocks = test("Mixer/theBlockSizeDoesNotChangeTheOutput") = []
{
    auto expected = renderInBlocks(960);
    check(!isSilent(expected.left));

    for (auto blockSize: {1, 64, 480})
    {
        auto output = renderInBlocks(blockSize);
        check(std::ranges::equal(output.left, expected.left));
        check(std::ranges::equal(output.right, expected.right));
    }
};

auto tQueueOrder = test("Mixer/theQueueDeliversEverythingInOrder") = []
{
    constexpr auto numMessages = 100000;
    auto queue = MessageQueue<int, 16> {};
    auto sender = std::thread {[&]
                               {
                                   for (auto next = 0; next < numMessages;)
                                   {
                                       if (queue.tryPush(next))
                                           ++next;
                                       else
                                           std::this_thread::yield();
                                   }
                               }};

    auto numInOrder = 0;

    for (auto received = 0; received < numMessages;)
    {
        if (auto message = queue.tryPop())
        {
            numInOrder += *message == received ? 1 : 0;
            ++received;
        }
        else
        {
            std::this_thread::yield();
        }
    }

    sender.join();
    check(numInOrder == numMessages);
    check(!queue.tryPop());
};

auto tTwoThreads = test("Mixer/voicesAreReusedSafelyWhileProcessing") = []
{
    auto mixer = Mixer {deviceRate};
    auto isDone = std::atomic<bool> {false};
    auto audio = std::thread {[&]
                              {
                                  auto output = Stereo {32};

                                  while (!isDone)
                                      output.process(mixer, 0, 32);
                              }};

    auto numStarted = 0;

    for (auto round = 0; round < 20000; ++round)
    {
        auto looping = round % 2 == 0;
        auto voice = mixer.start(makeConstantClip(20), {.looping = looping});
        mixer.setTargets(voice, {.gain = 0.5f, .pan = 0.5f});
        mixer.stop(voice, looping ? 0.0005f : 0.f);
        numStarted += voice.isValid() ? 1 : 0;
    }

    isDone = true;
    audio.join();
    check(numStarted > 0);

    render(mixer, 100);
    check(isSilent(render(mixer, 100).left));
};
} // namespace MixerTests
