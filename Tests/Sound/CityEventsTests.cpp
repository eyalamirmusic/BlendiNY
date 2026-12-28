#include <blendiny/Sound/Ambience.h>
#include <blendiny/Sound/CityEvents.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

using namespace nano;
using namespace blendiny::Sound;

namespace CityEventsTests
{
constexpr auto seed = std::uint32_t {4711};
constexpr auto step = .044f;

struct Interval
{
    double shortest = 0.0;
    double longest = 0.0;
};

struct HeardShot
{
    double time = 0.0;
    OneShot shot;
};

using HeardShots = eacp::Vector<HeardShot>;

CityEventConditions parkConditions()
{
    return {.park = 1.f, .openAir = 1.f};
}

CityEventConditions riverConditions()
{
    return {.water = .8f, .openAir = 1.f, .nearRiver = true, .waterPan = -.4f};
}

CityEventConditions avenueConditions()
{
    return {.openAir = 1.f, .city = 1.f, .trafficDensity = .9f};
}

CityEventConditions conditionsForEveryEvent()
{
    return {.park = .5f,
            .water = .8f,
            .openAir = 1.f,
            .city = 1.f,
            .trafficDensity = .9f,
            .nearRiver = true};
}

struct Player
{
    HeardShots play(double seconds, const CityEventConditions& conditions)
    {
        auto heard = HeardShots {};
        auto end = time + seconds;

        while (time < end)
        {
            time += step;

            for (auto& shot: events.advance(step, conditions))
                heard.add(HeardShot {time, shot});
        }

        return heard;
    }

    std::shared_ptr<const CityClips> clips = std::make_shared<const CityClips>();
    CityEvents events {clips, seed};
    double time = 0.0;
};

HeardShots only(const HeardShots& heard, const Clip& clip)
{
    auto result = HeardShots {};

    for (auto& entry: heard)
        if (entry.shot.clip.get() == &clip)
            result.add(entry);

    return result;
}

bool isWithin(double value, double low, double high)
{
    constexpr auto rounding = 1e-5;
    return value >= low - rounding && value <= high + rounding;
}

void checkIntervals(const HeardShots& heard, const Interval& range)
{
    check(heard.size() > 100);

    auto shortest = range.longest;
    auto longest = range.shortest;

    for (auto i = 1; i < heard.size(); ++i)
    {
        auto interval = heard[i].time - heard[i - 1].time;
        check(isWithin(interval, range.shortest, range.longest + step));

        shortest = std::min(shortest, interval);
        longest = std::max(longest, interval);
    }

    auto tenth = (range.longest - range.shortest) / 10;
    check(shortest < range.shortest + tenth);
    check(longest > range.longest - tenth);
}

void checkSilent(const CityEventConditions& conditions)
{
    check(Player {}.play(600, conditions).empty());
}

auto tIntervals = test("CityEvents/intervalsStayInTheirRanges") = []
{
    auto player = Player {};
    auto heard = player.play(20000, conditionsForEveryEvent());

    checkIntervals(only(heard, player.clips->birds[0]), {4, 16});
    checkIntervals(only(heard, player.clips->gull), {19, 42});
    checkIntervals(only(heard, player.clips->horn), {49, 112});
};

auto tSeed = test("CityEvents/seedDecidesTheSequence") = []
{
    auto first = Player {}.play(300, conditionsForEveryEvent());
    auto second = Player {}.play(300, conditionsForEveryEvent());

    check(!first.empty());
    check(first.size() == second.size());

    for (auto i = 0; i < std::min(first.size(), second.size()); ++i)
    {
        check(first[i].time == second[i].time);
        check(first[i].shot.settings.pan == second[i].shot.settings.pan);
        check(first[i].shot.settings.speed == second[i].shot.settings.speed);
    }

    auto other = Player {};
    other.events = CityEvents {other.clips, seed + 1000000};
    auto different = other.play(300, conditionsForEveryEvent());
    check(different[0].shot.settings.pan != first[0].shot.settings.pan);
};

auto tBirds = test("CityEvents/birdsCallTwoOrThreeTimesInAPark") = []
{
    auto player = Player {};
    auto heard = player.play(20000, parkConditions());
    auto numGroups = only(heard, player.clips->birds[0]).size();
    auto numThirdCalls = heard.size() - 2 * numGroups;

    check(numGroups > 100);
    check(only(heard, player.clips->birds[1]).size() == numGroups + numThirdCalls);
    check(std::abs((double) numThirdCalls / numGroups - .434) < .05);

    for (auto i = 0; i + 1 < heard.size(); ++i)
    {
        auto& shot = heard[i].shot;
        check(shot.bus == Bus::Dry);
        check(isWithin(shot.settings.pan, -.827, .827));

        if (shot.clip.get() != &player.clips->birds[0])
            continue;

        auto& answer = heard[i + 1].shot.settings;
        check(isWithin(shot.settings.gain, .122, .122));
        check(isWithin(shot.settings.speed, .836, 1.116));
        check(shot.settings.delaySeconds == 0.f);
        check(isWithin(answer.gain, .122 * .686, .122 * .686));
        check(answer.delaySeconds == .218f);
        check(answer.pan == shot.settings.pan);
        check(answer.speed == shot.settings.speed);
    }
};

auto tGull = test("CityEvents/gullCallsFromTheWater") = []
{
    auto player = Player {};
    auto heard = player.play(1000, riverConditions());

    check(!heard.empty());
    check(only(heard, player.clips->gull).size() == heard.size());

    for (auto& entry: heard)
    {
        check(entry.shot.bus == Bus::Dry);
        check(entry.shot.settings.pan == -.4f);
        check(isWithin(entry.shot.settings.gain, .0608, .0608));
        check(isWithin(entry.shot.settings.speed, .81, 1.047));
    }
};

auto tHorn = test("CityEvents/hornSoundsOnTheStreet") = []
{
    auto player = Player {};
    auto heard = player.play(2000, avenueConditions());

    check(!heard.empty());
    check(only(heard, player.clips->horn).size() == heard.size());

    for (auto& entry: heard)
    {
        check(entry.shot.bus == Bus::Street);
        check(entry.shot.settings.gain == .116f);
        check(isWithin(entry.shot.settings.pan, -.85, .85));
        check(isWithin(entry.shot.settings.speed, .89, 1.1));
    }
};

auto tBirdsGated = test("CityEvents/birdsNeedAParkInTheOpen") = []
{
    checkSilent({});

    auto conditions = parkConditions();
    conditions.park = .22f;
    checkSilent(conditions);

    conditions.park = .23f;
    check(!Player {}.play(600, conditions).empty());

    conditions = parkConditions();
    conditions.openAir = .2f;
    checkSilent(conditions);
};

auto tGullGated = test("CityEvents/gullNeedsAnOpenRiverWithoutPark") = []
{
    auto conditions = riverConditions();
    conditions.nearRiver = false;
    checkSilent(conditions);

    conditions = riverConditions();
    conditions.water = .52f;
    checkSilent(conditions);

    conditions = riverConditions();
    conditions.openAir = .6f;
    checkSilent(conditions);

    auto player = Player {};
    conditions = riverConditions();
    conditions.park = .56f;
    check(only(player.play(600, conditions), player.clips->gull).empty());
};

auto tHornGated = test("CityEvents/hornNeedsBusyAudibleStreets") = []
{
    auto conditions = avenueConditions();
    conditions.trafficDensity = .57f;
    checkSilent(conditions);

    conditions = avenueConditions();
    conditions.city = .6f;
    checkSilent(conditions);
};

auto tLongStep = test("CityEvents/longStepQueuesNothing") = []
{
    auto player = Player {};
    auto shots = player.events.advance(3600.f, conditionsForEveryEvent());

    auto numOf = [&](const Clip& clip)
    {
        auto matches = [&](const OneShot& shot) { return shot.clip.get() == &clip; };
        return std::count_if(shots.begin(), shots.end(), matches);
    };

    check(numOf(player.clips->birds[0]) == 1);
    check(numOf(player.clips->gull) == 1);
    check(numOf(player.clips->horn) == 1);
    check(player.play(3.9, conditionsForEveryEvent()).empty());
};

auto tHold = test("CityEvents/resumingAfterAHoldWaitsFirst") = []
{
    for (auto secondsBefore = 0; secondsBefore < 120; secondsBefore += 2)
    {
        auto player = Player {};
        player.play(secondsBefore, conditionsForEveryEvent());
        player.events.resumeAfterHold();

        auto resumed = player.time;
        auto heard = player.play(13, conditionsForEveryEvent());

        auto checkSilentFor = [&](const Clip& clip, double seconds)
        {
            for (auto& entry: only(heard, clip))
                check(entry.time - resumed >= seconds - 1e-5);
        };

        checkSilentFor(player.clips->birds[0], 1.5);
        checkSilentFor(player.clips->gull, 3);
        checkSilentFor(player.clips->horn, 12);
    }
};

auto tRestart = test("CityEvents/restartingBeginsTheFirstWaitsAgain") = []
{
    for (auto secondsBefore = 0; secondsBefore < 120; secondsBefore += 2)
    {
        auto player = Player {};
        player.play(secondsBefore, conditionsForEveryEvent());
        player.events.restart();

        auto restarted = player.time;
        auto heard = player.play(60, conditionsForEveryEvent());

        auto checkFirstWait = [&](const Clip& clip, const Interval& range)
        {
            auto matching = only(heard, clip);
            check(!matching.empty());

            if (!matching.empty())
                check(isWithin(matching[0].time - restarted,
                               range.shortest,
                               range.longest + step));
        };

        checkFirstWait(player.clips->birds[0], {1, 4});
        checkFirstWait(player.clips->gull, {12, 12});
        checkFirstWait(player.clips->horn, {25, 59});
    }
};

auto tOwnership = test("CityEvents/shotsKeepTheirClipsAlive") = []
{
    auto player = Player {};
    auto heard = player.play(20, parkConditions());
    check(!heard.empty());

    auto bank = std::weak_ptr<const CityClips> {player.clips};
    player.events = CityEvents {std::make_shared<const CityClips>(), seed};
    player.clips.reset();
    check(!bank.expired());

    heard.clear();
    check(bank.expired());
};

auto tFromInputs = test("CityEvents/conditionsFollowTheAmbience") = []
{
    auto inputs = SoundInputs {};
    inputs.park = 0.4f;
    inputs.water = 0.6f;
    inputs.waterPan = -0.7f;
    inputs.nearRiver = true;
    inputs.trafficDensity = 0.3f;

    auto outdoors = CityEventConditions::from(inputs);
    check(outdoors.park == 0.4f);
    check(outdoors.water == 0.6f);
    check(outdoors.waterPan == -0.7f);
    check(outdoors.nearRiver);
    check(outdoors.trafficDensity == 0.3f);
    check(outdoors.openAir == 1.f);
    check(outdoors.city == mixAmbience(inputs).streetGain);

    inputs.underground = 1.f;
    inputs.waterPan.reset();

    auto station = CityEventConditions::from(inputs);
    check(station.openAir == 0.f);
    check(station.city < 0.05f);
    check(station.waterPan == mixAmbience(inputs).waves.pan);
};
} // namespace CityEventsTests
