#include "ClipFamilies.h"
#include "ClipTools.h"

namespace blendiny::Sound
{
namespace
{
Clip makeOarlock(RandomStream& random)
{
    auto bend = 191 + 33 * random.unit();

    return strike(
        random,
        .329,
        [bend](double t, const NoiseBands& noise)
        {
            auto phase =
                tau * bend * (.93 * t + .12 * t * t) + .18 * std::sin(51 * t);
            auto strain = .115 * std::sin(phase) + .091 * std::sin(phase * 2.021)
                          + .05 * std::sin(phase * 3.63);
            auto knock = .29 * noise.low + .15 * noise.mid + .15 * std::sin(683 * t);

            return knock * decay(t, 54)
                   + (strain + .079 * noise.mid)
                         * std::pow(arch(std::min(t, .328), .328), 2)
                         * (.65 + .23 * std::sin(143 * t));
        });
}

Clip makeOarPull(RandomStream& random, int variant)
{
    return strike(random,
                  1.061,
                  [variant](double t, const NoiseBands& noise)
                  {
                      auto surge = swell(t, 34) * decay(t, 2.7)
                                   * (.78 + .179 * std::sin(29 * t + variant)
                                      + .086 * std::cos(116 * t));
                      auto water =
                          1.73 * noise.low + 1.09 * noise.mid + .49 * noise.high;
                      auto splash = .51 * noise.low + .29 * noise.high;

                      return surge * water + splash * decay(t, 18);
                  });
}

Clip makeOarDrip(RandomStream& random)
{
    return strike(random,
                  .856,
                  [](double t, const NoiseBands& noise)
                  {
                      auto water =
                          1.03 * noise.low + .523 * noise.mid + .451 * noise.high;
                      return water * swell(t, 52) * decay(t, 9.7);
                  });
}

struct BubbleSpread
{
    int count = 0;
    double startSeconds = 0.0;
    double lowestHz = 0.0;
    double hzRange = 0.0;
    double level = 0.0;
};

void addOarBubbles(Clip& clip, RandomStream& random, const BubbleSpread& spread)
{
    for (auto i = 0; i < spread.count; ++i)
    {
        auto bubble = Bubble {.numSamples = 1040,
                              .pitchRise = .000381,
                              .fadeIn = 1.0 / 29,
                              .decay = std::exp(-.0062)};

        auto startSeconds =
            .018 + spread.startSeconds * std::pow(random.unit(), 1.78);
        bubble.start = (int) (clip.sampleRate * startSeconds);
        bubble.hz = spread.lowestHz + spread.hzRange * std::pow(random.unit(), 2);

        auto lateness = (double) bubble.start / clip.samples.size();
        bubble.level = random.unit() * spread.level * (1 - .73 * lateness);

        addBubble(clip, bubble);
    }
}

Clip makeFreewheel(RandomStream& random)
{
    constexpr auto numClicks = 30;
    constexpr auto clickSpacing = 600;
    constexpr auto clickSamples = 358;

    auto clip = makeSilence(.75);

    for (auto click = 0; click < numClicks; ++click)
    {
        auto gain = .128 + .081 * random.unit();

        for (auto i = 0; i < clickSamples; ++i)
        {
            auto tick = random.white() + .58 * std::sin(.997 * i)
                        + .411 * std::sin(.639 * i);

            clip.samples[click * clickSpacing + i] =
                (float) (gain * tick * std::min(1.0, .33 * i) * std::exp(-.022 * i));
        }
    }

    return clip;
}

Clip makeHoof(RandomStream& random, double hz, double shoeHz)
{
    constexpr auto toeDelay = .014;

    return strike(random,
                  .218,
                  [hz, shoeHz](double t, const NoiseBands& noise)
                  {
                      auto pulse =
                          .338 * std::sin(tau * hz * t + .427 * std::sin(79 * t))
                          + .19 * sine(t, 2.364 * hz) + 1.29 * noise.low;
                      auto iron = .12 * sine(t, shoeHz) + .093 * sine(t, 1761)
                                  + .279 * noise.high + .791 * noise.mid;
                      auto heel = pulse * decay(t, 48) + iron * decay(t, 124);

                      if (t <= toeDelay)
                          return heel;

                      auto toeTime = t - toeDelay;
                      auto toe = .311 * noise.mid + .173 * sine(toeTime, 1.61 * hz);

                      return heel + toe * decay(toeTime, 77);
                  });
}

Clip makeTack(RandomStream& random)
{
    constexpr auto echoDelay = .071;

    return strike(random,
                  .427,
                  [](double t, const NoiseBands& noise)
                  {
                      auto jingle = .064 * std::sin(14715 * t)
                                    + .078 * std::sin(17939 * t) + .124 * noise.high;
                      auto first = jingle * decay(t, 25);

                      if (t <= echoDelay)
                          return first;

                      auto echoTime = t - echoDelay;
                      auto echo = .079 * std::sin(15171 * echoTime)
                                  + .059 * std::sin(19212 * echoTime)
                                  + .136 * noise.mid;

                      return first + echo * decay(echoTime, 27);
                  });
}

Clip makeSpring(RandomStream& random)
{
    constexpr auto seconds = .433;

    return strike(random,
                  seconds,
                  [](double t, const NoiseBands& noise)
                  {
                      auto phase =
                          tau * (173 * t + 122 * t * t) + .177 * std::sin(240 * t);
                      auto creak = .079 * std::sin(phase) + .193 * noise.low
                                   + .074 * noise.mid;

                      return creak * (.53 + .47 * std::sin(105 * t))
                             * std::pow(arch(t, seconds), 2);
                  });
}
} // namespace

void addRowing(CityClips& clips, RandomStream& random)
{
    for (auto i = 0; i < clips.rowing.size(); ++i)
    {
        auto& stroke = clips.rowing[i];

        stroke.lock = makeOarlock(random);
        stroke.pull = makeOarPull(random, i);
        stroke.drip = makeOarDrip(random);

        addOarBubbles(stroke.pull, random, {28, .491, 225, 1531, .071});
        addOarBubbles(stroke.drip, random, {44, .689, 673, 2431, .115});
    }
}

void addBicycleClips(CityClips& clips, RandomStream& random)
{
    clips.bikeLock = strike(random,
                            .268,
                            [](double t, const NoiseBands& noise)
                            {
                                auto knock = .73 * noise.low + .31 * noise.high
                                             + .254 * std::sin(1266 * t);
                                auto clink = .151 * std::sin(4743 * t)
                                             + .108 * std::sin(7948 * t)
                                             + .069 * std::sin(10704 * t);

                                return knock * decay(t, 50) + clink * decay(t, 21);
                            });

    clips.freewheel = makeFreewheel(random);
}

void addCarriageClips(CityClips& clips, RandomStream& random)
{
    clips.hooves[0] = makeHoof(random, 139, 946);
    clips.hooves[1] = makeHoof(random, 168, 967);
    clips.hooves[2] = makeHoof(random, 145, 988);
    clips.hooves[3] = makeHoof(random, 161, 1009);

    clips.tack = makeTack(random);
    clips.spring = makeSpring(random);
}
} // namespace blendiny::Sound
