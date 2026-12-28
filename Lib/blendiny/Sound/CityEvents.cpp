#include "CityEvents.h"

#include "Ambience.h"

#include <algorithm>
#include <utility>

namespace blendiny::Sound
{
namespace
{
OneShot makeShot(ClipPtr clip, float gain, float pan, float speed)
{
    auto shot = OneShot {};
    shot.clip = std::move(clip);
    shot.settings.gain = gain;
    shot.settings.pan = pan;
    shot.settings.speed = speed;
    return shot;
}
} // namespace

CityEventConditions CityEventConditions::from(const SoundInputs& inputs)
{
    auto clarity = OutdoorClarity::of(inputs);

    return {.park = inputs.park,
            .water = inputs.water,
            .openAir = clarity.openAir,
            .city = clarity.city,
            .trafficDensity = inputs.trafficDensity,
            .nearRiver = inputs.nearRiver,
            .waterPan = panOfWater(inputs)};
}

void CityEvents::Countdown::waitAtLeast(double seconds)
{
    secondsLeft = std::max(secondsLeft, seconds);
}

CityEvents::CityEvents(std::shared_ptr<const CityClips> clipsToUse,
                       std::uint32_t seed)
    : clips(std::move(clipsToUse))
    , random(seed)
{
    restart();
}

OneShots CityEvents::advance(float seconds, const CityEventConditions& conditions)
{
    birds.advance(seconds);
    gull.advance(seconds);
    horn.advance(seconds);

    auto shots = OneShots {};

    if (birds.isOver())
    {
        birds.start(randomBetween(4, 16));
        addBirds(shots, conditions);
    }

    if (gull.isOver())
    {
        gull.start(randomBetween(19, 42));
        addGull(shots, conditions);
    }

    if (horn.isOver())
    {
        horn.start(randomBetween(49, 112));
        addHorn(shots, conditions);
    }

    return shots;
}

void CityEvents::resumeAfterHold()
{
    birds.waitAtLeast(1.5);
    gull.waitAtLeast(3);
    horn.waitAtLeast(12);
}

void CityEvents::restart()
{
    birds.start(randomBetween(1, 4));
    gull.start(12);
    horn.start(randomBetween(25, 59));
}

double CityEvents::randomBetween(double low, double high)
{
    return low + random.unit() * (high - low);
}

void CityEvents::addBirds(OneShots& shots, const CityEventConditions& conditions)
{
    constexpr auto quietestPark = .225f;
    constexpr auto chanceOfThirdCall = .434;

    auto audiblePark = conditions.park * conditions.openAir;

    if (audiblePark <= quietestPark)
        return;

    auto gain = .122f * audiblePark;
    auto pan = (float) randomBetween(-.827, .827);
    auto speed = (float) randomBetween(.836, 1.116);

    auto addCall = [&](int bird, float level, float pitch, float delaySeconds)
    {
        auto call =
            makeShot({clips, &clips->birds[bird]}, gain * level, pan, speed * pitch);
        call.settings.delaySeconds = delaySeconds;
        shots.add(call);
    };

    addCall(0, 1.f, 1.f, 0.f);
    addCall(1, .686f, 1.f, .218f);

    if (random.unit() > 1.0 - chanceOfThirdCall)
        addCall(1, .62f, 1.054f, .512f);
}

void CityEvents::addGull(OneShots& shots, const CityEventConditions& conditions)
{
    constexpr auto quietestWater = .522f;
    constexpr auto mostPark = .55f;

    auto audibleWater = conditions.water * conditions.openAir;

    if (!conditions.nearRiver || audibleWater <= quietestWater
        || conditions.park >= mostPark)
        return;

    auto speed = (float) randomBetween(.81, 1.047);

    shots.add(makeShot(
        {clips, &clips->gull}, .076f * audibleWater, conditions.waterPan, speed));
}

void CityEvents::addHorn(OneShots& shots, const CityEventConditions& conditions)
{
    constexpr auto quietestTraffic = .578f;

    if (conditions.trafficDensity * conditions.city <= quietestTraffic)
        return;

    auto pan = (float) randomBetween(-.85, .85);
    auto speed = (float) randomBetween(.89, 1.1);

    auto shot = makeShot({clips, &clips->horn}, .116f, pan, speed);
    shot.bus = Bus::Street;
    shots.add(shot);
}
} // namespace blendiny::Sound
