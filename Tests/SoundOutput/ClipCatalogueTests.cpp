#include <blendiny/SoundOutput/ClipCatalogue.h>

#include <blendiny/Sound/ClipBank.h>
#include <blendiny/Sound/VehicleClips.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <set>

using namespace nano;

namespace ClipCatalogueTests
{
using namespace blendiny;

// Both banks hold nothing but clips.
constexpr auto numClipsInBanks =
    (int) ((sizeof(Sound::CityClips) + sizeof(Sound::VehicleClips))
           / sizeof(Sound::Clip));

auto tCatalogueIsComplete = test("ClipCatalogue/listsEveryClipOnce") = []
{
    auto catalogue = SoundOutput::makeClipCatalogue();
    auto names = std::set<std::string> {};
    auto clips = std::set<const Sound::Clip*> {};

    for (const auto& entry: catalogue)
    {
        names.insert(entry.name);
        clips.insert(entry.clip.get());
        check(entry.getSeconds() > 0.0);
    }

    check(catalogue.size() == numClipsInBanks);
    check((int) names.size() == numClipsInBanks);
    check((int) clips.size() == numClipsInBanks);
};

auto tCatalogueFullGain = test("ClipCatalogue/noClipClipsAtItsFullGain") = []
{
    constexpr auto roundingError = 1.e-6f;

    for (const auto& entry: SoundOutput::makeClipCatalogue())
    {
        auto peak = 0.f;

        for (auto sample: entry.clip->samples)
            peak = std::max(peak, std::abs(sample));

        check(entry.fullGain <= 1.f);
        check(peak * entry.fullGain <= 1.f + roundingError);

        if (peak <= 1.f)
            check(entry.fullGain == 1.f);
        else
            check(peak * entry.fullGain >= 1.f - roundingError);
    }
};

auto tCatalogueFindsByName = test("ClipCatalogue/findsAClipByItsName") = []
{
    auto catalogue = SoundOutput::makeClipCatalogue();

    check(SoundOutput::findClip(catalogue, "chime") != nullptr);
    check(SoundOutput::findClip(catalogue, "no-such-clip") == nullptr);
};
} // namespace ClipCatalogueTests
