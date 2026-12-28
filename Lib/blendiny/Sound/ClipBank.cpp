#include "ClipBank.h"

#include "ClipFamilies.h"
#include "ClipTools.h"

namespace blendiny::Sound
{
namespace
{
constexpr auto cityBankSeed = std::uint32_t {91971};

void addBeds(CityClips& clips, RandomStream& random)
{
    constexpr auto seconds = 4.91;
    constexpr auto fadeSamples = 440.0;

    clips.rumble = makeSilence(seconds);
    clips.rush = makeSilence(seconds);
    clips.hiss = makeSilence(seconds);
    clips.leaves = makeSilence(seconds);

    auto slow = OnePole {.008};
    auto low = OnePole {.048};
    auto mid = OnePole {.17};
    auto high = OnePole {.62};

    auto numSamples = clips.rumble.samples.size();

    for (auto i = 0; i < numSamples; ++i)
    {
        auto noise = random.white();
        slow.follow(noise);
        low.follow(noise);
        mid.follow(noise);
        high.follow(noise);

        auto bass = low.value - slow.value;
        auto body = mid.value - low.value;
        auto treble = high.value - mid.value;

        auto fade = edgeFade(i, numSamples, fadeSamples, fadeSamples);
        auto gusts = .67 + .23 * std::sin(i * .00051) + .17 * std::sin(i * .000137);

        clips.rumble.samples[i] = (float) (bass * 3.51 * fade);
        clips.rush.samples[i] = (float) ((body * 2.02 + bass * 1.03) * fade);
        clips.hiss.samples[i] = (float) (treble * fade);
        clips.leaves.samples[i] = (float) ((treble * .39 + body) * gusts * fade);
    }
}

void addTonalLoops(CityClips& clips)
{
    constexpr auto seconds = 1.0;

    clips.hum = makeSilence(seconds);
    clips.engine = makeSilence(seconds);
    clips.drive = makeSilence(seconds);

    auto numSamples = clips.hum.samples.size();

    for (auto i = 0; i < numSamples; ++i)
    {
        auto angle = i * tau / clips.hum.sampleRate;
        auto partial = [angle](double level, double hz)
        { return level * std::sin(hz * angle); };

        clips.hum.samples[i] = (float) (partial(.214, 60) + partial(.079, 119)
                                        + partial(.155, 120) + partial(.048, 240));

        clips.drive.samples[i] = (float) (partial(.123, 118) + partial(.089, 180)
                                          + partial(.047, 237) + partial(.022, 479));

        auto firing = 43 * angle + partial(.17, 2) + partial(.044, 7);
        auto harmonics = .209 * std::sin(firing) + .128 * std::sin(firing * 2)
                         + .079 * std::sin(firing * 3) + .041 * std::sin(firing * 5)
                         + .018 * std::sin(firing * 9);

        clips.engine.samples[i] = (float) (harmonics * (1 + partial(.129, 4)));
    }
}
} // namespace

std::uint32_t RandomStream::next()
{
    state = 1664525u * state + 1013904223u;
    return state;
}

double RandomStream::white()
{
    return next() / 2147483648.0 - 1.0;
}

double RandomStream::unit()
{
    return next() / 4294967296.0;
}

CityClips makeCityClips()
{
    auto clips = CityClips {};
    auto random = RandomStream {cityBankSeed};

    addBeds(clips, random);
    addTonalLoops(clips);
    addFootsteps(clips, random);
    addStreetClips(clips, random);
    addParkClips(clips, random);
    addRowing(clips, random);
    addBicycleClips(clips, random);
    addCarriageClips(clips, random);

    return clips;
}
} // namespace blendiny::Sound
