#include "ClipFamilies.h"
#include "ClipTools.h"

namespace blendiny::Sound
{
namespace
{
struct Sole
{
    double hz = 0.0;
    double thump = 0.0;
    double edge = 0.0;
    double grit = 0.0;
    double ringDecay = 51.0;
};

Clip makeFootstep(RandomStream& random, const Sole& sole)
{
    constexpr auto toeDelay = .071;

    return strike(
        random,
        .324,
        [&sole](double t, const NoiseBands& noise)
        {
            auto heel = decay(t, 34);
            auto toe = t > toeDelay ? decay(t - toeDelay, 32) : 0.0;
            auto ring = sine(t, sole.hz - 37 * t) * decay(t, sole.ringDecay);
            auto scuff = swell(t, 62) * decay(t, 11)
                         * (1 + .32 * std::sin(152 * t) + .29 * std::sin(248 * t));

            auto thump =
                .241 * ring + 1.68 * noise.low * heel + .43 * noise.low * toe;
            auto edge =
                (.6 * noise.mid + .431 * noise.high) * (decay(t, 85) + .48 * toe);
            auto grit = (noise.mid + noise.high) * scuff;

            return sole.thump * thump + sole.edge * edge + sole.grit * grit;
        });
}

// phaseTurns(seconds) counts whole cycles of the call's sweeping pitch.
template <typename PhaseTurns>
Clip makeBirdCall(RandomStream& random, PhaseTurns&& phaseTurns)
{
    constexpr auto seconds = .306;

    return strike(random,
                  seconds,
                  [&phaseTurns](double t, const NoiseBands&)
                  {
                      auto phase = tau * phaseTurns(t) + .416 * std::sin(72 * t);
                      return .174 * std::sin(phase) * std::pow(arch(t, seconds), 2);
                  });
}

Clip makeSubwayDoors(RandomStream& random)
{
    constexpr auto seconds = 1.51;

    return strike(random,
                  seconds,
                  [](double t, const NoiseBands& noise)
                  {
                      auto motor = sine(t, 194 + 16 * t - 5 * t * t);
                      auto slide = .41 * noise.low + .27 * noise.mid
                                   + .23 * noise.high + .066 * motor;

                      return slide * std::min({1.0, t * 6, (seconds - t) * 5});
                  });
}

Clip makeBrakeSqueal(RandomStream& random)
{
    constexpr auto seconds = 2.43;

    return strike(random,
                  seconds,
                  [](double t, const NoiseBands& noise)
                  {
                      auto squeal = std::sin(tau * (1281 * t - 17 * t * t)
                                             + .427 * std::sin(38 * t))
                                    + .383 * sine(t, 1288 - 17 * t);
                      auto flutter =
                          .68 + .173 * std::sin(21 * t) + .14 * std::sin(32 * t);

                      return (.095 * squeal + .115 * noise.mid + .149 * noise.high)
                             * flutter * std::pow(arch(t, seconds), 2);
                  });
}
} // namespace

void addFootsteps(CityClips& clips, RandomStream& random)
{
    auto& steps = clips.footsteps;

    steps.road = makeFootstep(random, {93, .81, .34, .071});
    steps.concrete = makeFootstep(random, {128, .88, .54, .073});
    steps.stone = makeFootstep(random, {151, .83, .59, .102});
    steps.tile = makeFootstep(random, {183, .93, .71, .038});
    steps.wood = makeFootstep(random, {108, 1, .43, .047, 24});
    steps.soft = makeFootstep(random, {87, .42, .095, .088});
    steps.grass = makeFootstep(random, {73, .38, .227, .358});
    steps.gravel = makeFootstep(random, {89, .63, .435, .37});
    steps.sand = makeFootstep(random, {72, .42, .19, .31});
}

void addStreetClips(CityClips& clips, RandomStream& random)
{
    clips.joint = strike(random,
                         .27,
                         [](double t, const NoiseBands& noise)
                         {
                             return .89 * noise.low * decay(t, 19)
                                    + .46 * noise.mid * decay(t, 47)
                                    + .158 * std::sin(541 * t) * decay(t, 27);
                         });

    clips.latch = strike(
        random,
        .36,
        [](double t, const NoiseBands& noise)
        {
            auto knock = noise.low + .63 * noise.mid + .19 * noise.high;
            return knock * decay(t, 26) + .096 * std::sin(1294 * t) * decay(t, 17);
        });

    clips.air = strike(random,
                       .83,
                       [](double t, const NoiseBands& noise)
                       {
                           return (.87 * noise.mid + .63 * noise.high) * swell(t, 71)
                                  * decay(t, 5.1);
                       });

    clips.doors = makeSubwayDoors(random);

    clips.chime = strike(random,
                         .988,
                         [](double t, const NoiseBands&)
                         {
                             auto tone = .253 * sine(t, 784) + .052 * sine(t, 1571)
                                         + .024 * sine(t, 2351);
                             return tone * swell(t, 223) * decay(t, 4.86);
                         });

    constexpr auto gullSeconds = 1.45;

    clips.gull =
        strike(random,
               gullSeconds,
               [](double t, const NoiseBands&)
               {
                   auto turns = 724 * t + 237 * t * t - 158 * t * t * t;
                   auto phase = tau * turns + .73 * std::sin(53 * t);

                   return .176 * std::sin(phase) * std::pow(arch(t, gullSeconds), 3);
               });

    clips.horn = strike(random,
                        .387,
                        [](double t, const NoiseBands&)
                        {
                            auto tone = .141 * sine(t, 404) + .114 * sine(t, 503)
                                        + .047 * sine(t, 805);
                            return tone * std::min(1.0, 25 * t)
                                   * decay(std::max(0.0, t - .233), 21);
                        });

    clips.brake = makeBrakeSqueal(random);

    clips.birds[0] = makeBirdCall(
        random, [](double t) { return 1590 * t + 3120 * t * t - 7031 * t * t * t; });
    clips.birds[1] =
        makeBirdCall(random, [](double t) { return 2372 * t - 2200 * t * t; });
}
} // namespace blendiny::Sound
