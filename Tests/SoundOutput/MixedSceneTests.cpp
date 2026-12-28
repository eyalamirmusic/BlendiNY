#include <blendiny/SoundOutput/MixedScene.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

using namespace nano;

namespace MixedSceneTests
{
using namespace blendiny::SoundOutput;

constexpr auto sampleRate = 48000;

const StereoRecording& getScene()
{
    static const auto scene = recordMixedScene(makeClipCatalogue(), sampleRate);
    return scene;
}

double energyOf(const eacp::Vector<float>& samples, double from, double to)
{
    auto sum = 0.0;

    for (auto i = (int) (from * sampleRate); i < (int) (to * sampleRate); ++i)
        sum += samples[i] * samples[i];

    return sum;
}

double energyBetween(double from, double to)
{
    return energyOf(getScene().left, from, to)
           + energyOf(getScene().right, from, to);
}

auto tSceneIsClean = test("MixedScene/isFiniteAndDoesNotClip") = []
{
    const auto& scene = getScene();

    check(scene.left.size() == 12 * sampleRate);
    check(scene.right.size() == scene.left.size());

    auto isClean = [](float sample)
    { return std::isfinite(sample) && std::abs(sample) <= 1.f; };

    check(std::all_of(scene.left.begin(), scene.left.end(), isClean));
    check(std::all_of(scene.right.begin(), scene.right.end(), isClean));
};

auto tSceneCarPasses = test("MixedScene/carPassesFromLeftToRight") = []
{
    const auto& scene = getScene();

    // Each second holds one step of either foot.
    check(energyOf(scene.left, 3.0, 4.0) > 1.1 * energyOf(scene.right, 3.0, 4.0));
    check(energyOf(scene.right, 5.0, 6.0) > 1.1 * energyOf(scene.left, 5.0, 6.0));
};

auto tSceneHolds = test("MixedScene/menuTurnsTheCityDown") = []
{
    check(energyBetween(9.0, 9.4) < 0.1 * energyBetween(7.2, 7.6));
    check(energyBetween(10.4, 10.8) > 10.0 * energyBetween(9.0, 9.4));
};

auto tSceneMutes = test("MixedScene/onlyTheMenuSoundIsHeardWhileMuted") = []
{
    check(energyBetween(11.1, 11.39) == 0.0);
    check(energyBetween(11.4, 11.6) > 0.0);
};
} // namespace MixedSceneTests
