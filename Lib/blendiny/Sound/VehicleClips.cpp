#include "VehicleClips.h"

#include "ClipTools.h"

#include <initializer_list>

namespace blendiny::Sound
{
namespace
{
constexpr auto vehicleBankSeed = std::uint32_t {72173};

// In both kinds of layer, `at` is in seconds and `seconds` is the time to fall
// by a factor of e. Braces evaluate the members in order, which keeps the random
// draws in Blendi's order.
struct Resonance
{
    double at = 0.0;
    double hz = 0.0;
    double seconds = 0.0;
    double level = 0.0;

    // The share of its pitch that it gains, or loses, as it dies away.
    double sweep = 0.0;
};

struct Crunch
{
    double at = 0.0;
    double seconds = 0.0;
    double level = 0.0;

    // 0 is all low noise, 1 is all high noise.
    double brightness = 0.0;
};

// Calls source(index) for each sample until the layer has died away or the clip
// ends.
template <typename Source>
void addDecaying(
    Clip& clip, double at, double seconds, double level, Source&& source)
{
    constexpr auto audibleDecays = 7;

    auto start = (int) std::lround(at * clip.sampleRate);
    auto decaySamples = seconds * clip.sampleRate;
    auto numSamples = std::min(clip.samples.size() - start,
                               (int) std::lround(decaySamples * audibleDecays));
    auto drag = std::exp(-1 / decaySamples);

    for (auto i = 0; i < numSamples; ++i)
    {
        auto& sample = clip.samples[start + i];
        sample = (float) (sample + source(i) * level);
        level *= drag;
    }
}

void addResonances(Clip& clip, std::initializer_list<Resonance> resonances)
{
    constexpr auto fadeInSamples = 12.0;

    for (const auto& [at, hz, seconds, level, sweep]: resonances)
    {
        auto phase = 0.0;
        auto phaseStep = tau * hz / clip.sampleRate;
        auto decaySamples = seconds * clip.sampleRate;

        auto ring = [&, sweep = sweep](int i)
        {
            phase += phaseStep * (1 + sweep * i / (i + decaySamples));
            return std::sin(phase) * std::min(1.0, i / fadeInSamples);
        };

        addDecaying(clip, at, seconds, level, ring);
    }
}

void addCrunches(Clip& clip,
                 RandomStream& random,
                 std::initializer_list<Crunch> crunches)
{
    constexpr auto fadeInSamples = 7.0;

    for (const auto& [at, seconds, level, brightness]: crunches)
    {
        auto low = OnePole {.076};
        auto high = OnePole {.714};

        auto crush = [&, brightness = brightness](int i)
        {
            auto noise = random.white();
            low.follow(noise);
            high.follow(noise);

            auto dark = 3.1 * low.value * (1 - brightness);
            auto bright = (high.value - low.value) * brightness;
            return (dark + bright) * std::min(1.0, i / fadeInSamples);
        };

        addDecaying(clip, at, seconds, level, crush);
    }
}

void addMotorLoops(VehicleClips& clips)
{
    constexpr auto seconds = .25;

    clips.inverter = makeSilence(seconds);
    clips.gear = makeSilence(seconds);

    auto numSamples = clips.inverter.samples.size();

    for (auto i = 0; i < numSamples; ++i)
    {
        auto turn = tau * i / numSamples;
        auto motor = 16 * turn + .044 * std::sin(4 * turn) + .023 * std::sin(turn);

        clips.inverter.samples[i] =
            (float) (.31 * std::sin(motor) + .128 * std::sin(2 * motor + .26)
                     + .059 * std::sin(3 * motor) + .114 * std::sin(.5 * motor));

        clips.gear.samples[i] =
            (float) (.123 * std::sin(4 * motor + .11 * std::sin(turn))
                     + .058 * std::sin(5 * motor) + .077 * std::sin(2.75 * motor)
                     + .041 * std::sin(6.25 * motor));
    }
}

Clip makeDoorLatch(RandomStream& random)
{
    auto clip = makeSilence(.504);

    addCrunches(clip,
                random,
                {{0, .009, .138, .416},
                 {.014, .022, .477, .573},
                 {.047, .012, .296, .483},
                 {.057, .023, .663, .734},
                 {.082, .032, .233, .487},
                 {.15, .063, .061, .29},
                 {.297, .047, .034, .425},
                 {.354, .015, .124, .319}});

    addResonances(clip,
                  {{.004, 284, .017, .09},
                   {.016, 446, .025, .188, -.114},
                   {.02, 1678, .016, .135},
                   {.022, 179, .03, .145, -.109},
                   {.06, 334, .032, .268, -.151},
                   {.067, 932, .018, .241},
                   {.085, 146, .036, .126, -.041},
                   {.103, 482, .016, .089},
                   {.347, 137, .024, .057, -.038}});

    return clip;
}

void addRushOfAir(Clip& clip, RandomStream& random)
{
    auto air = OnePole {.189};
    auto hull = OnePole {.028};
    auto numSamples = clip.samples.size();

    for (auto i = 0; i < numSamples; ++i)
    {
        auto noise = random.white();
        air.follow(noise);
        hull.follow(noise);

        auto time = (double) i / clip.sampleRate;
        auto swing = std::pow(arch(i, numSamples), 1.37);
        auto flutter = .81 + .163 * std::sin(31 * time);

        clip.samples[i] =
            (float) ((.127 * air.value + .266 * hull.value) * swing * flutter);
    }
}

Clip makeDoorSwing(RandomStream& random)
{
    auto clip = makeSilence(.473);

    addRushOfAir(clip, random);
    addCrunches(clip, random, {{.002, .028, .169, .529}, {.317, .017, .12, .218}});
    addResonances(clip,
                  {{.006, 159, .037, .137, -.216}, {.304, 128, .045, .128, -.079}});

    return clip;
}

Clip makeDoorClose(RandomStream& random)
{
    auto clip = makeSilence(.617);

    addCrunches(clip,
                random,
                {{0, .023, .141, .213},
                 {.014, .033, .361, .667},
                 {.028, .021, .643, .734},
                 {.038, .018, .577, .791},
                 {.049, .047, .374, .176},
                 {.166, .019, .119, .228},
                 {.235, .028, .068, .308},
                 {.297, .056, .026, .311}});

    addResonances(clip,
                  {{.004, 138, .022, .095, -.092},
                   {.014, 641, .027, .192, -.13},
                   {.029, 1096, .02, .206},
                   {.022, 264, .034, .357, -.123},
                   {.026, 481, .024, .177},
                   {.041, 872, .016, .163, -.092},
                   {.049, 94, .049, .386, -.22},
                   {.052, 159, .039, .272, -.098},
                   {.072, 61, .053, .184, -.142},
                   {.092, 336, .019, .061},
                   {.168, 123, .028, .063, -.061}});

    return clip;
}

Clip makeSeatBelt(RandomStream& random)
{
    constexpr auto numWebbingTicks = 8;

    auto clip = makeSilence(.331);

    addCrunches(clip, random, {{0, .067, .104, .79}});

    for (auto tick = 0; tick < numWebbingTicks; ++tick)
        addCrunches(clip, random, {{.004 + .011 * tick, .005, .054, .822}});

    addCrunches(clip,
                random,
                {{.104, .006, .381, .791},
                 {.134, .012, .319, .573},
                 {.182, .006, .118, .592}});

    addResonances(clip,
                  {{.107, 1938, .017, .155},
                   {.113, 682, .022, .181},
                   {.133, 982, .011, .184},
                   {.134, 384, .023, .136, -.068}});

    return clip;
}

Clip makeRelay(RandomStream& random)
{
    auto clip = makeSilence(.093);

    addCrunches(clip, random, {{0, .0037, .269, .696}, {.008, .003, .151, .713}});
    addResonances(clip,
                  {{0, 1375, .0064, .269},
                   {.003, 811, .01, .19, -.023},
                   {.008, 519, .009, .14}});

    return clip;
}

Clip makeAxle(RandomStream& random)
{
    auto clip = makeSilence(.314);

    addResonances(clip,
                  {{0, 93, .061, .438, -.429}, {.004, 167, .029, .197, -.236}});
    addCrunches(clip, random, {{0, .039, .633, .182}, {.049, .016, .224, .46}});

    return clip;
}

Clip makeBumper(RandomStream& random)
{
    constexpr auto numHits = 13;

    auto clip = makeSilence(.389);

    for (auto hit = 0; hit < numHits; ++hit)
    {
        auto isFirst = hit == 0;
        auto at = isFirst ? 0.0 : .002 + .197 * std::pow(random.unit(), 2);
        auto strength = 1 - 3.63 * at;
        auto crunchLevel = strength * (isFirst ? .694 : .467);

        addCrunches(
            clip, random, {{at, .004 + .017 * random.unit(), crunchLevel, .703}});
        addResonances(clip,
                      {{at,
                        328 + 940 * random.unit(),
                        .015 + .013 * random.unit(),
                        .126 * strength,
                        -.229}});
    }

    addResonances(clip, {{.015, 271, .043, .219, -.352}});

    return clip;
}

Clip makeBodywork(RandomStream& random)
{
    constexpr auto numHits = 36;

    auto clip = makeSilence(.673);

    for (auto hit = 0; hit < numHits; ++hit)
    {
        auto isFirst = hit == 0;
        auto at = isFirst ? 0.0 : .013 + .381 * std::pow(random.unit(), 1.72);
        auto strength = 1 - 1.93 * at;
        auto crunchLevel = strength * (isFirst ? .671 : .319);

        addCrunches(
            clip, random, {{at, .012 + .027 * random.unit(), crunchLevel, .576}});
        addResonances(clip,
                      {{at,
                        91 + 1381 * std::pow(random.unit(), 1.47),
                        .019 + .037 * random.unit(),
                        .157 * strength,
                        -.321 + .49 * random.unit()}});
    }

    addResonances(clip,
                  {{0, 107, .146, .572, -.471}, {.084, 223, .061, .337, -.422}});

    return clip;
}

Clip makeFragments(RandomStream& random)
{
    constexpr auto numFragments = 106;

    auto clip = makeSilence(.923);

    addCrunches(clip, random, {{0, .036, .567, .996}});

    for (auto fragment = 0; fragment < numFragments; ++fragment)
    {
        auto at = .009 + .755 * std::pow(random.unit(), 2.33);
        auto strength = 1 - at;
        auto hz = 1992 + 4331 * random.unit();
        auto ringLevel = .109 * strength;

        addResonances(clip,
                      {{at, hz, .004 + .019 * random.unit(), ringLevel, .038},
                       {at, 1.413 * hz, .005, ringLevel}});
        addCrunches(clip,
                    random,
                    {{at, .002 + .009 * random.unit(), .319 * strength, .943}});
    }

    return clip;
}

Clip makeSetts(RandomStream& random)
{
    constexpr auto numStones = 31;

    auto clip = makeSilence(1);

    for (auto stone = 0; stone < numStones; ++stone)
    {
        auto at = (stone + .413 * random.unit()) / numStones;

        addCrunches(
            clip,
            random,
            {{at, .008 + .01 * random.unit(), .338 + .281 * random.unit(), .26}});
        addResonances(clip, {{at, 109 + 76 * random.unit(), .014, .133, -.28}});
    }

    return clip;
}

Clip makeRubber(RandomStream& random)
{
    auto clip = makeSilence(1.37);
    auto radiansPerHz = tau / clip.sampleRate;

    auto hiss = OnePole {.657};
    auto rub = OnePole {.032};
    auto drift = OnePole {.0011};
    auto flex = OnePole {.00048};
    auto squeal = 0.0;
    auto undertone = 0.0;

    for (auto& sample: clip.samples)
    {
        auto noise = random.white();
        hiss.follow(noise);
        rub.follow(noise);
        drift.follow(noise);
        flex.follow(rub.value);

        squeal += radiansPerHz * (882 + 1231 * drift.value + 914 * rub.value);
        undertone +=
            radiansPerHz
            * (1307 - 1407 * flex.value + 1141 * drift.value + 1197 * rub.value);

        auto grip = .86 + std::clamp(9 * flex.value, -.36, .36);
        auto tones = .271 * std::sin(squeal) + .13 * std::sin(undertone)
                     + .064 * std::sin(2 * squeal - .39);

        sample = (float) ((tones + .293 * (hiss.value - rub.value)) * grip);
    }

    return clip;
}

void addTreadNoise(Clip& clip, RandomStream& random)
{
    auto low = OnePole {.019};
    auto mid = OnePole {.202};
    auto sharp = OnePole {.694};
    auto sub = OnePole {.016};
    auto bed = OnePole {.0015};
    auto dust = OnePole {.00048};

    for (auto& sample: clip.samples)
    {
        auto noise = random.white();
        low.follow(noise);
        mid.follow(noise);
        sharp.follow(noise);
        sub.follow(low.value);
        bed.follow(noise);
        dust.follow(bed.value);

        auto pressure =
            .784 + std::clamp(11 * bed.value + 17 * dust.value, -.43, .43);
        auto blocks =
            .829 * (low.value - sub.value) + 1.13 * (mid.value - low.value);

        sample = (float) (blocks * pressure + .324 * (sharp.value - mid.value));
    }
}

Clip makeContact(RandomStream& random)
{
    constexpr auto numBitsOfGrit = 34;

    auto clip = makeSilence(2.247);

    addTreadNoise(clip, random);

    for (auto grit = 0; grit < numBitsOfGrit; ++grit)
        addCrunches(clip,
                    random,
                    {{2.194 * random.unit(),
                      .007 + .012 * random.unit(),
                      .091 + .309 * random.unit(),
                      .58}});

    return clip;
}

Clip makeScrape(RandomStream& random)
{
    constexpr auto seconds = 1.117;
    constexpr auto numCatches = 139;

    auto clip = makeSilence(seconds);

    for (auto i = 0; i < numCatches; ++i)
    {
        auto at = seconds * random.unit();

        addCrunches(clip,
                    random,
                    {{at, .005 + .032 * random.unit(), .461 * random.unit(), .769}});
        addResonances(clip, {{at, 151 + 1275 * random.unit(), .014, .143, -.157}});
    }

    return clip;
}

void normalise(Clip& clip, double fadeInSamples)
{
    constexpr auto targetPeak = .932;
    constexpr auto fadeOutSamples = 170.0;

    auto peak = 0.f;

    for (auto sample: clip.samples)
        peak = std::max(peak, std::abs(sample));

    auto gain = targetPeak / peak;
    auto numSamples = clip.samples.size();

    for (auto i = 0; i < numSamples; ++i)
    {
        auto fade = edgeFade(i, numSamples, fadeInSamples, fadeOutSamples);
        clip.samples[i] = (float) (clip.samples[i] * gain * fade);
    }
}

void normaliseAllButMotorLoops(VehicleClips& clips)
{
    constexpr auto strikeFadeSamples = 9.0;
    constexpr auto slideFadeSamples = 253.0;

    for (auto clip: {&clips.doorLatch,
                     &clips.doorSwing,
                     &clips.doorClose,
                     &clips.seatBelt,
                     &clips.relay,
                     &clips.axle,
                     &clips.bumper,
                     &clips.bodywork,
                     &clips.fragments,
                     &clips.setts})
        normalise(*clip, strikeFadeSamples);

    for (auto clip: {&clips.rubber, &clips.contact, &clips.scrape})
        normalise(*clip, slideFadeSamples);
}
} // namespace

VehicleClips makeVehicleClips()
{
    auto clips = VehicleClips {};
    addMotorLoops(clips);

    auto random = RandomStream {vehicleBankSeed};
    auto collisionRandom = random;

    clips.doorLatch = makeDoorLatch(random);
    clips.doorSwing = makeDoorSwing(random);
    clips.doorClose = makeDoorClose(random);
    clips.seatBelt = makeSeatBelt(random);
    clips.relay = makeRelay(random);

    random = collisionRandom;

    clips.axle = makeAxle(random);
    clips.bumper = makeBumper(random);
    clips.bodywork = makeBodywork(random);
    clips.fragments = makeFragments(random);
    clips.setts = makeSetts(random);
    clips.rubber = makeRubber(random);
    clips.contact = makeContact(random);
    clips.scrape = makeScrape(random);

    normaliseAllButMotorLoops(clips);

    return clips;
}
} // namespace blendiny::Sound
