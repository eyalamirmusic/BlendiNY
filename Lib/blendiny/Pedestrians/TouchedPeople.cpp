#include "TouchedPeople.h"

#include <algorithm>
#include <utility>

namespace blendiny::Pedestrians
{
namespace
{
constexpr auto secondsToVanish = 0.2;
constexpr auto secondsToReturn = 1.3;

// Of the city's clock, over which nobody sees the change.
constexpr auto longestFrame = 0.33;
} // namespace

void TouchedPeople::update(eacp::Vector<PedestrianAppearance>& people,
                           const CarInTheWay* car,
                           double citySeconds)
{
    auto seconds =
        citySeconds - lastUpdate.value_or(citySeconds - 2.0 * longestFrame);
    auto hasJumped = seconds < 0.0 || seconds > longestFrame;
    lastUpdate = citySeconds;

    if (hasJumped)
        shares.clear();

    if (car == nullptr && shares.empty())
        return;

    auto before = std::exchange(shares, {});

    for (auto& person: people)
    {
        auto known = before.find(person.id);
        auto share = known == before.end() ? 1.0 : known->second;
        auto isReached = car != nullptr
                         && (share < 1.0 ? car->leavesNoRoomAt(person.position)
                                         : car->touches(person.position));

        if (hasJumped)
            share = isReached ? 0.0 : 1.0;
        else if (isReached)
            share = std::max(0.0, share - seconds / secondsToVanish);
        else
            share = std::min(1.0, share + seconds / secondsToReturn);

        if (share == 1.0)
            continue;

        shares[person.id] = share;
        person.opacity *= (float) share;
    }

    people.eraseIf([](auto& person) { return person.opacity <= 0.f; });
}
} // namespace blendiny::Pedestrians
