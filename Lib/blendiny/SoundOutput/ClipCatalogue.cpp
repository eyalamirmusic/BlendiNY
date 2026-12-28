#include "ClipCatalogue.h"

#include <blendiny/Sound/ClipBank.h>
#include <blendiny/Sound/VehicleClips.h>

#include <eacp/Core/Utils/Strings.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

namespace blendiny::SoundOutput
{
namespace
{
using eacp::Strings::concat;

float peakOf(const Sound::Clip& clip)
{
    auto peak = 0.f;

    for (auto sample: clip.samples)
        peak = std::max(peak, std::abs(sample));

    return peak;
}

// Every entry shares the ownership of its whole bank.
template <typename Bank>
class BankLister
{
public:
    BankLister(ClipCatalogue& catalogueToFill, Bank bankToList)
        : catalogue(catalogueToFill)
        , bank(std::make_shared<const Bank>(std::move(bankToList)))
    {
    }

    const Bank& getBank() const { return *bank; }

    void addLoop(std::string name, const Sound::Clip& clip)
    {
        add(std::move(name), clip, true);
    }

    void addOneShot(std::string name, const Sound::Clip& clip)
    {
        add(std::move(name), clip, false);
    }

private:
    void add(std::string name, const Sound::Clip& clip, bool looping)
    {
        catalogue.add({std::move(name),
                       Sound::ClipPtr {bank, &clip},
                       looping,
                       1.f / std::max(1.f, peakOf(clip))});
    }

    ClipCatalogue& catalogue;
    std::shared_ptr<const Bank> bank;
};

void addCityClips(ClipCatalogue& catalogue)
{
    auto lister = BankLister {catalogue, Sound::makeCityClips()};
    const auto& clips = lister.getBank();

    lister.addLoop("rumble", clips.rumble);
    lister.addLoop("rush", clips.rush);
    lister.addLoop("hiss", clips.hiss);
    lister.addLoop("leaves", clips.leaves);
    lister.addLoop("hum", clips.hum);
    lister.addLoop("engine", clips.engine);
    lister.addLoop("drive", clips.drive);

    const auto& steps = clips.footsteps;
    lister.addOneShot("step-road", steps.road);
    lister.addOneShot("step-concrete", steps.concrete);
    lister.addOneShot("step-stone", steps.stone);
    lister.addOneShot("step-tile", steps.tile);
    lister.addOneShot("step-wood", steps.wood);
    lister.addOneShot("step-soft", steps.soft);
    lister.addOneShot("step-grass", steps.grass);
    lister.addOneShot("step-gravel", steps.gravel);
    lister.addOneShot("step-sand", steps.sand);

    lister.addOneShot("joint", clips.joint);
    lister.addOneShot("air", clips.air);
    lister.addOneShot("latch", clips.latch);
    lister.addOneShot("doors", clips.doors);
    lister.addOneShot("chime", clips.chime);
    lister.addOneShot("gull", clips.gull);
    lister.addOneShot("horn", clips.horn);
    lister.addOneShot("brake", clips.brake);

    for (auto i = 0; i < clips.birds.size(); ++i)
        lister.addOneShot(concat("bird-", i + 1), clips.birds[i]);

    lister.addLoop("wash", clips.wash);
    lister.addOneShot("cup", clips.cup);
    lister.addOneShot("tags", clips.tags);
    lister.addOneShot("scuff", clips.scuff);

    for (auto i = 0; i < clips.rowing.size(); ++i)
    {
        const auto& stroke = clips.rowing[i];
        lister.addOneShot(concat("rowing-", i + 1, "-lock"), stroke.lock);
        lister.addOneShot(concat("rowing-", i + 1, "-pull"), stroke.pull);
        lister.addOneShot(concat("rowing-", i + 1, "-drip"), stroke.drip);
    }

    lister.addOneShot("bike-lock", clips.bikeLock);
    lister.addLoop("freewheel", clips.freewheel);

    for (auto i = 0; i < clips.hooves.size(); ++i)
        lister.addOneShot(concat("hoof-", i + 1), clips.hooves[i]);

    lister.addOneShot("tack", clips.tack);
    lister.addOneShot("spring", clips.spring);
}

void addVehicleClips(ClipCatalogue& catalogue)
{
    auto lister = BankLister {catalogue, Sound::makeVehicleClips()};
    const auto& clips = lister.getBank();

    lister.addLoop("car-inverter", clips.inverter);
    lister.addLoop("car-gear", clips.gear);
    lister.addOneShot("car-door-latch", clips.doorLatch);
    lister.addOneShot("car-door-swing", clips.doorSwing);
    lister.addOneShot("car-door-close", clips.doorClose);
    lister.addOneShot("car-seat-belt", clips.seatBelt);
    lister.addOneShot("car-relay", clips.relay);
    lister.addOneShot("car-axle", clips.axle);
    lister.addOneShot("car-bumper", clips.bumper);
    lister.addOneShot("car-bodywork", clips.bodywork);
    lister.addOneShot("car-fragments", clips.fragments);
    lister.addLoop("car-setts", clips.setts);
    lister.addLoop("car-rubber", clips.rubber);
    lister.addLoop("car-contact", clips.contact);
    lister.addLoop("car-scrape", clips.scrape);
}
} // namespace

double NamedClip::getSeconds() const
{
    return (double) clip->samples.size() / clip->sampleRate;
}

ClipCatalogue makeClipCatalogue()
{
    auto catalogue = ClipCatalogue {};
    addCityClips(catalogue);
    addVehicleClips(catalogue);
    return catalogue;
}

Sound::ClipPtr findClip(const ClipCatalogue& catalogue, std::string_view name)
{
    for (const auto& entry: catalogue)
        if (entry.name == name)
            return entry.clip;

    return nullptr;
}
} // namespace blendiny::SoundOutput
