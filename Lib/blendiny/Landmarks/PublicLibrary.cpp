#include "PublicLibrary.h"

#include "LandmarkEntries.h"
#include "TierStack.h"

namespace blendiny::Landmarks
{
namespace PublicLibrary
{
namespace
{
// The plan, heights and colours are from districts/library.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
void addMass(Landmark& landmark, const World::Ring& plan, float bottom, float top)
{
    constexpr auto limestoneTint = 17;

    auto& tier = landmark.tiers.create();
    tier.bottom = bottom;
    tier.top = top;
    tier.outline = plan;
    tier.faces.resize(plan.size());
    tier.look.type = Towers::olderOfficeWalls;
    tier.look.tint = limestoneTint;
    tier.roofColour = buff;
    Towers::makeBlank(tier, mist);

    if (bottom == 0.f)
        tier.groundStoreyHeight = top;
}
} // namespace

void addBody(Landmark& landmark)
{
    constexpr auto behindTheFront = 37.57f;
    constexpr auto frontOfReadingRooms = 8.98f;
    constexpr auto frontTop = 24.7f;
    constexpr auto top = 31.57f;
    constexpr auto innerEnd = 44.92f;

    addMass(landmark,
            Towers::block(-flankWall, backWall, flankWall, frontOfReadingRooms),
            0.f,
            top);
    addMass(
        landmark,
        Towers::block(-flankWall, frontOfReadingRooms, flankWall, behindTheFront),
        0.f,
        frontTop);
    addMass(
        landmark,
        Towers::block(-flankWall, frontOfReadingRooms, -innerEnd, behindTheFront),
        frontTop,
        top);
    addMass(landmark,
            Towers::block(innerEnd, frontOfReadingRooms, flankWall, behindTheFront),
            frontTop,
            top);
}
} // namespace PublicLibrary

Landmark publicLibrary()
{
    auto landmark = Landmark {};
    landmark.name = "The New York Public Library";
    landmark.bins = {1034194};
    landmark.frame = {{-466.10f, -3729.15f}, 1.63354f};

    PublicLibrary::addBody(landmark);
    PublicLibrary::addWings(landmark);
    PublicLibrary::addPortico(landmark);
    PublicLibrary::addRoof(landmark);
    PublicLibrary::addSides(landmark);
    PublicLibrary::addTerrace(landmark);
    PublicLibrary::addLions(landmark);

    return landmark;
}
} // namespace blendiny::Landmarks
