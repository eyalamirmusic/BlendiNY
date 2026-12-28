#include "ClipFamilies.h"
#include "ClipTools.h"

namespace blendiny::Sound
{
namespace
{
void addRushingWater(Clip& wash, RandomStream& random)
{
    auto air = OnePole {.69};
    auto edge = OnePole {.242};
    auto wave = OnePole {.068};

    for (auto& sample: wash.samples)
    {
        auto noise = random.white();
        air.follow(noise);
        edge.follow(noise);
        wave.follow(noise);

        sample = (float) (.588 * (air.value - edge.value)
                          + .604 * (edge.value - wave.value));
    }
}

void addFountainBubbles(Clip& wash, RandomStream& random)
{
    constexpr auto numBubbles = 508;
    constexpr auto bubbleSamples = 960;

    auto lastStart = wash.samples.size() - bubbleSamples;

    for (auto i = 0; i < numBubbles; ++i)
    {
        auto bubble = Bubble {.numSamples = bubbleSamples,
                              .pitchRise = .000362,
                              .fadeIn = .051,
                              .silentBelow = .00041};

        bubble.start = (int) (random.unit() * lastStart);
        bubble.hz = 684 + 2008 * std::pow(random.unit(), 1.73);
        bubble.level = .016 + .117 * std::pow(random.unit(), 1.94);
        bubble.decay = .9894 + .0078 * random.unit();

        addBubble(wash, bubble);
    }
}

Clip makeWash(RandomStream& random)
{
    constexpr auto fadeSamples = 540.0;

    auto wash = makeSilence(3.847);
    addRushingWater(wash, random);
    addFountainBubbles(wash, random);

    auto numSamples = wash.samples.size();

    for (auto i = 0; i < numSamples; ++i)
    {
        auto fade = edgeFade(i, numSamples, fadeSamples, fadeSamples);
        wash.samples[i] = (float) (wash.samples[i] * fade);
    }

    return wash;
}
} // namespace

void addParkClips(CityClips& clips, RandomStream& random)
{
    clips.wash = makeWash(random);

    clips.cup = strike(random,
                       .271,
                       [](double t, const NoiseBands& noise)
                       {
                           auto bell = .173 * sine(t, 1272) + .064 * sine(t, 2682)
                                       + .033 * sine(t, 4081);
                           return (.35 * noise.mid + .31 * noise.high) * decay(t, 94)
                                  + bell * decay(t, 23);
                       });

    clips.tags = strike(random,
                        .291,
                        [](double t, const NoiseBands& noise)
                        {
                            auto jingle = .19 * sine(t, 2243) + .134 * sine(t, 3042);
                            return (jingle + .217 * noise.high) * decay(t, 34)
                                   + .11 * (noise.low + noise.mid) * decay(t, 15);
                        });

    clips.scuff = strike(random,
                         .421,
                         [](double t, const NoiseBands& noise)
                         {
                             auto scrape = .68 * noise.mid + .56 * noise.low
                                           + .18 * noise.high;
                             return scrape * swell(t, 64) * decay(t, 10)
                                    * (.794 + .29 * std::sin(114 * t));
                         });
}
} // namespace blendiny::Sound
