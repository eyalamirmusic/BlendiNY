#include "MadisonSquareGardenWings.h"

#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

namespace blendiny::Landmarks
{
// The sizes and colours are from districts/penn.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace GardenWing
{
namespace
{
using eacp::Maths::Vec3;
using Shapes::SrgbColour;

constexpr auto paleStone = SrgbColour {0xcf, 0xc6, 0xb8};
constexpr auto roofSteel = SrgbColour {0x92, 0x98, 0x9f};
constexpr auto bandGrey = SrgbColour {0xa6, 0xa9, 0xa8};
constexpr auto skirtBronze = SrgbColour {0x67, 0x54, 0x48};
constexpr auto finBronze = SrgbColour {0x7b, 0x73, 0x6c};
constexpr auto doorIron = SrgbColour {0x36, 0x36, 0x38};
constexpr auto dark = SrgbColour {0x19, 0x1e, 0x24};
constexpr auto unlitScreen = SrgbColour {0x2b, 0x35, 0x41};
constexpr auto windowGlass = SrgbColour {0x38, 0x44, 0x58};
constexpr auto navy = SrgbColour {0x0f, 0x38, 0x61};
constexpr auto crownBlue = SrgbColour {0x24, 0x67, 0x83};

constexpr auto middleZ = -0.378f;

// Below the pavement, which is level here.
constexpr auto foot = -0.6f;

// Its z points at Eighth Avenue, and its x downtown.
constexpr auto headhouseFront = Frame {{-75.66f, middleZ}, -eacp::Maths::halfPi};

Solid block(SrgbColour colour, const Vec3& middle, const Vec3& size)
{
    return {.shape = box(middle, size), .colour = colour};
}

Solid standing(SrgbColour colour, const Vec3& middle, const Vec3& size)
{
    auto top = middle.y + size.y * 0.5f;
    auto height = top - foot;

    return block(colour,
                 {middle.x, foot + height * 0.5f, middle.z},
                 {size.x, height, size.z});
}

void addScreen(eacp::Vector<Solid>& solids, float across)
{
    constexpr auto height = 14.673f;

    solids.add(block(dark, {across, height, 0.3f}, {12.262f, 8.361f, 0.7f}));
    solids.add(block(unlitScreen, {across, height, 0.66f}, {11.832f, 7.941f, 0.1f}));
}

void addDoors(eacp::Vector<Solid>& solids)
{
    constexpr auto pitch = 7.38f;

    for (auto post = -4; post <= 4; ++post)
        solids.add(standing(doorIron,
                            {pitch * (float) post, 1.701f, 0.763f},
                            {0.249f, 3.39f, 0.171f}));

    for (auto side: {-1.f, 1.f})
        for (auto door: {0.5f, 1.5f, 3.5f})
            solids.add(standing(
                dark, {side * door * pitch, 1.481f, 0.77f}, {5.9f, 2.955f, 0.12f}));
}

SolidGroup headhouse()
{
    auto solids = eacp::Vector<Solid> {
        standing(paleStone, {0.f, 10.43f, -10.53f}, {70.19f, 20.86f, 21.056f}),
        block(roofSteel, {0.f, 21.024f, -10.523f}, {70.74f, 0.483f, 21.573f}),
        block(windowGlass, {0.f, 22.421f, -8.256f}, {68.1f, 2.45f, 12.43f}),
        block(bandGrey, {0.f, 4.99f, 0.223f}, {70.23f, 2.97f, 0.52f}),
        standing(skirtBronze, {0.f, 2.003f, 0.296f}, {69.91f, 3.966f, 0.88f}),
        block(navy, {0.f, 5.249f, 0.793f}, {24.237f, 2.445f, 0.759f})};

    for (auto fin = -6; fin <= 6; ++fin)
        solids.add(block(finBronze,
                         {5.55f * (float) fin, 13.587f, 0.164f},
                         {0.195f, 14.629f, 0.373f}));

    for (auto height: {6.672f, 11.227f, 19.62f})
        solids.add(block(doorIron, {0.f, height, 0.3f}, {70.378f, 0.176f, 0.7f}));

    for (auto side: {-1.f, 1.f})
        addScreen(solids, side * 20.398f);

    addDoors(solids);

    return {.places = {headhouseFront}, .solids = std::move(solids)};
}

// One of the two glazed towers over the entrances, at an angle to the avenue.
struct EntranceTower
{
    static constexpr auto top = 28.488f;

    // Downtown is 1, uptown is -1.
    Frame frame() const
    {
        return {headhouseFront.toWorld({side * 33.829f, -5.052f}),
                headhouseFront.turn + side * 0.478f};
    }

    World::Ring outline() const
    {
        auto ring = World::Ring {};

        for (auto corner:
             Towers::centredBlock({side * 4.946f, -3.464f}, 17.244f, 6.857f))
            ring.add(frame().toWorld(corner));

        return ring;
    }

    SolidGroup signs() const
    {
        return {.places = {frame()},
                .solids = {block(crownBlue,
                                 {side * 4.997f, 26.925f, 0.074f},
                                 {17.432f, 2.466f, 0.281f}),
                           block(navy,
                                 {side * 7.368f, 5.123f, 0.47f},
                                 {12.616f, 2.329f, 1.363f})}};
    }

    float side = 1.f;
};

// Its ends reach into the drum and into Penn 2.
constexpr auto hallWest = 56.f;
constexpr auto hallEast = 99.8f;

World::Ring hallOutline()
{
    constexpr auto halfWidth = 23.17f;

    return Towers::block(
        hallWest, middleZ - halfWidth, hallEast, middleZ + halfWidth);
}

SolidGroup hallRoof()
{
    constexpr auto west = 67.28f;
    constexpr auto length = hallEast - west;

    return {
        .places = {Frame {{west + length * 0.5f, middleZ}, 0.f}},
        .solids = {block(paleStone, {0.f, 28.91f, 0.f}, {length, 7.84f, 48.47f})}};
}
} // namespace
} // namespace GardenWing

GardenWings gardenWings()
{
    using namespace GardenWing;
    constexpr auto hallTop = 25.14f;
    constexpr auto headhouseDepth = 21.058f;
    constexpr auto skirtFront = 0.85f;
    constexpr auto halfHeadhouse = 35.12f;

    auto stack =
        Towers::Stack {.look = Towers::glassWalls(3), .storeys = {3.522f, 4.f}};
    auto wings = GardenWings {};

    wings.solidGroups.add(headhouse());
    wings.streetWalls.add(Towers::block(headhouseFront.centre.x - skirtFront,
                                        middleZ - halfHeadhouse,
                                        headhouseFront.centre.x + headhouseDepth,
                                        middleZ + halfHeadhouse));

    for (auto tower: {EntranceTower {-1.f}, EntranceTower {1.f}})
    {
        stack.add(tower.outline(), 0.f, EntranceTower::top);
        wings.solidGroups.add(tower.signs());
        wings.streetWalls.add(tower.outline());
    }

    stack.add(hallOutline(), 0.f, hallTop);
    wings.solidGroups.add(hallRoof());
    wings.streetWalls.add(hallOutline());

    wings.tiers = std::move(stack.tiers);
    return wings;
}
} // namespace blendiny::Landmarks
