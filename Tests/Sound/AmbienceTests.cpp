#include <blendiny/Sound/Ambience.h>

#include <eacp/Core/Maths/Constants.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

using namespace nano;
using namespace blendiny::Sound;

namespace AmbienceTests
{
using eacp::Maths::nearlyEqual;
using eacp::Maths::pi;
using Samples = eacp::Vector<float>;

constexpr auto deviceRate = 48000;
constexpr auto numAmbientLoops = 8;
constexpr auto breezeAtStart = 1.099f;

bool matches(float value, float expected)
{
    return nearlyEqual(value, expected, 1.e-4f);
}

std::shared_ptr<CityClips> makeSilentClips()
{
    auto clips = std::make_shared<CityClips>();

    for (auto* clip: {&clips->rumble, &clips->rush, &clips->leaves, &clips->hum})
        clip->samples.resize(1000, 0.f);

    return clips;
}

std::shared_ptr<CityClips> makeClipsWithOnly(Clip CityClips::* audible)
{
    auto clips = makeSilentClips();
    auto& samples = ((*clips).*audible).samples;
    std::fill(samples.begin(), samples.end(), 1.f);
    return clips;
}

float renderPeak(Mixer& mixer, int numSamples)
{
    auto left = Samples {};
    auto right = Samples {};
    left.resize(numSamples);
    right.resize(numSamples);
    mixer.process({left.data(), numSamples}, {right.data(), numSamples});

    auto peak = 0.f;

    for (auto index = 0; index < numSamples; ++index)
        peak = std::max({peak, std::abs(left[index]), std::abs(right[index])});

    return peak;
}

float settledPeak(Clip CityClips::* audible, const SoundInputs& inputs)
{
    auto mixer = Mixer {deviceRate};
    auto ambience = Ambience {mixer, makeClipsWithOnly(audible), 1};
    ambience.update(inputs);

    renderPeak(mixer, 2 * deviceRate);
    return renderPeak(mixer, 1000);
}

int countFreeLoops(Mixer& mixer)
{
    auto clips = makeSilentClips();
    auto count = 0;

    while (mixer.start({clips, &clips->hum}, {.looping = true}).isValid())
        ++count;

    return count;
}

auto tEmptyStreet = test("Ambience/emptyStreet") = []
{
    auto mix = mixAmbience({});

    check(matches(mix.leftAir.gain, 0.046f));
    check(matches(mix.rightAir.gain, 0.038f * 1.144f));
    check(matches(mix.distantCity.gain, 0.104f * breezeAtStart));
    check(matches(mix.leaves.gain, 0.016f * breezeAtStart));
    check(mix.waves.gain == 0.f);
    check(mix.flyingWind.gain == 0.f);
    check(mix.ventilation.gain == 0.f);
    check(mix.hum.gain == 0.f);

    check(matches(mix.streetGain, 1.f));
    check(nearlyEqual(mix.streetCutoffHz, 8206.f, 0.01f));
    check(matches(mix.earlyReflection, 0.022f));
    check(matches(mix.lateReflection, 0.014f));
};

auto tPark = test("Ambience/parkRaisesLeavesAndLowersTraffic") = []
{
    auto street = mixAmbience({.trafficDensity = 0.5f});
    auto park = mixAmbience({.park = 1.f, .treePan = 1.f, .trafficDensity = 0.5f});

    check(park.leaves.gain > street.leaves.gain);
    check(matches(park.leaves.gain, 0.219f * breezeAtStart));
    check(matches(*park.leaves.pan, 0.39f));

    check(park.streetGain < street.streetGain);
    check(matches(park.streetGain, 0.237f));
};

auto tUnderground = test("Ambience/undergroundClosesTheStreetFilter") = []
{
    auto mix = mixAmbience({.park = 1.f, .water = 1.f, .underground = 1.f});

    check(mix.streetCutoffHz == 376.f);
    check(mix.leaves.gain == 0.f);
    check(mix.waves.gain == 0.f);
    check(matches(mix.ventilation.gain, 0.076f));
    check(matches(mix.hum.gain, 0.092f));
    check(matches(mix.earlyReflection, 0.301f));
    check(matches(mix.lateReflection, 0.265f));

    check(matches(mixAmbience({.underground = 1.f}).streetGain, 0.04f));
};

auto tTraffic = test("Ambience/trafficRaisesTheAir") = []
{
    auto mix = mixAmbience({.trafficDensity = 1.f});

    check(matches(mix.leftAir.gain, 0.099f));
    check(matches(mix.rightAir.gain, 0.094f * 1.144f));
    check(matches(mix.distantCity.gain, 0.156f * breezeAtStart));
};

auto tHall = test("Ambience/hallShutsTheStreetOut") = []
{
    auto mix = mixAmbience({.hall = 1.f, .quiet = 1.f, .facades = 1.f});

    check(mix.streetGain == 0.f);
    check(mix.streetCutoffHz == 376.f);
    check(matches(mix.ventilation.gain, 0.037f));
    check(matches(mix.hum.gain, 0.044f));
    check(matches(mix.earlyReflection, 0.332f));
    check(matches(mix.lateReflection, 0.291f));
};

auto tFacades = test("Ambience/facadesRaiseTheReflections") = []
{
    auto mix = mixAmbience({.facades = 1.f});

    check(matches(mix.earlyReflection, 0.161f));
    check(matches(mix.lateReflection, 0.09f));
};

auto tVehicle = test("Ambience/vehicleMufflesTheStreet") = []
{
    auto closed = mixAmbience({.enclosure = 1.f});
    check(matches(closed.streetGain, 0.347f));
    check(nearlyEqual(closed.streetCutoffHz, 376.f + 7830.f * 0.172f, 0.01f));

    auto byWindow = mixAmbience({.enclosure = 1.f, .window = 1.f});
    check(matches(byWindow.streetGain, 0.347f * 1.123f));
    check(nearlyEqual(byWindow.streetCutoffHz, 376.f + 7830.f * 0.215f, 0.01f));
};

auto tRoadTunnel = test("Ambience/roadTunnelEchoes") = []
{
    auto open = mixAmbience({.roadTunnel = 1.f});
    check(matches(open.streetGain, 0.27f));
    check(nearlyEqual(open.streetCutoffHz, 376.f + 7830.f * 0.28f, 0.01f));
    check(matches(open.earlyReflection, 0.299f));
    check(matches(open.lateReflection, 0.232f));

    auto closed = mixAmbience({.roadTunnel = 1.f, .enclosure = 1.f});
    check(matches(closed.earlyReflection, 0.022f + 0.277f * 0.64f));
};

auto tFlying = test("Ambience/flyingLeavesTheCityBehind") = []
{
    auto takeOff = mixAmbience({.flyingHeight = 2.f});
    check(matches(takeOff.flyingWind.gain, 0.018f * breezeAtStart));
    check(matches(*takeOff.flyingWind.speed, 0.443f));
    check(matches(takeOff.streetGain, 1.f));

    auto high = mixAmbience({.flyingHeight = 200.f, .park = 1.f, .water = 1.f});
    check(matches(high.flyingWind.gain, 0.106f * breezeAtStart));
    check(matches(*high.flyingWind.speed, 0.793f));
    check(high.streetCutoffHz == 376.f);
    check(high.leaves.gain == 0.f);
    check(high.waves.gain == 0.f);
    check(matches(mixAmbience({.flyingHeight = 200.f}).streetGain, 0.127f));
};

auto tFlyingOverHall = test("Ambience/flyingIgnoresHalls") = []
{
    auto mix = mixAmbience({.flyingHeight = 2.f, .hall = 1.f, .quiet = 1.f});

    check(matches(mix.streetGain, 1.f));
    check(mix.hum.gain == 0.f);
    check(matches(mix.earlyReflection, 0.022f));
};

auto tWaves = test("Ambience/wavesComeFromTheWater") = []
{
    auto ashore = mixAmbience({.water = 1.f, .waterPan = -0.6f});
    check(matches(ashore.waves.gain, 0.19f));
    check(matches(*ashore.waves.pan, -0.6f));
    check(matches(*ashore.waves.speed, 0.856f));
    check(matches(ashore.streetGain, 0.54f));

    check(matches(*mixAmbience({.water = 1.f}).waves.pan, 0.31f));
    check(matches(*mixAmbience({.yaw = pi, .water = 1.f}).waves.pan, -0.31f));
};

auto tMovesWithTime = test("Ambience/movesWithTheClock") = []
{
    auto mix = mixAmbience({.seconds = 2.0, .water = 1.f});

    check(matches(mix.leftAir.gain, 0.046f * (1.f + 0.145f * std::sin(0.864f))));
    check(matches(mix.rightAir.gain, 0.038f * (1.f + 0.144f * std::cos(0.548f))));
    check(matches(mix.leaves.gain,
                  0.016f
                      * (1.f + 0.13f * std::sin(1.26f) + 0.099f * std::cos(2.66f))));
    check(matches(mix.waves.gain,
                  0.19f + 0.041f * std::sin(1.62f) + 0.031f * std::sin(3.38f)));
    check(matches(*mix.waves.speed, 0.856f + 0.1f * std::sin(0.62f)));
};

auto tHeardPark = test("Ambience/parkIsHeardThroughTheMixer") = []
{
    auto street = SoundInputs {};
    auto park = SoundInputs {.park = 1.f};

    check(settledPeak(&CityClips::leaves, park)
          > 5.f * settledPeak(&CityClips::leaves, street));

    auto distantStreet = settledPeak(&CityClips::rumble, street);
    auto distantPark = settledPeak(&CityClips::rumble, park);
    check(distantPark > 0.f);
    check(distantPark < 0.3f * distantStreet);
};

auto tKeepsVoices = test("Ambience/keepsOneVoicePerLoop") = []
{
    auto mixer = Mixer {deviceRate};
    auto ambience = Ambience {mixer, makeSilentClips(), 1};

    for (auto update = 0; update < 20; ++update)
    {
        ambience.update({.seconds = update * 0.044});
        renderPeak(mixer, 2112);
    }

    check(countFreeLoops(mixer) == Mixer::maxLoops - numAmbientLoops);
};

auto tReturnsVoices = test("Ambience/returnsItsVoices") = []
{
    auto mixer = Mixer {deviceRate};

    {
        auto ambience = Ambience {mixer, makeSilentClips(), 1};
        ambience.update({});
        renderPeak(mixer, 1000);
    }

    renderPeak(mixer, deviceRate / 10);
    check(countFreeLoops(mixer) == Mixer::maxLoops);
};

auto tAfterHold = test("Ambience/comesBackAfterAHold") = []
{
    auto mixer = Mixer {deviceRate};
    auto ambience = Ambience {mixer, makeClipsWithOnly(&CityClips::leaves), 1};
    auto park = SoundInputs {.park = 1.f};

    ambience.update(park);
    renderPeak(mixer, deviceRate);
    auto before = renderPeak(mixer, 1000);

    mixer.setHeld(true);
    renderPeak(mixer, deviceRate);
    check(renderPeak(mixer, 1000) < 0.01f * before);

    mixer.setHeld(false);
    ambience.update(park);
    renderPeak(mixer, 2 * deviceRate);
    check(renderPeak(mixer, 1000) > 0.95f * before);
};
} // namespace AmbienceTests
