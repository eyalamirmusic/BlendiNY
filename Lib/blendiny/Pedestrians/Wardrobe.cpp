// Ported from Manhattan's parts/walkers.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "Wardrobe.h"

#include "PersonHash.h"

#include <array>
#include <bit>
#include <cmath>

namespace blendiny::Pedestrians
{
using eacp::Maths::Vec3;
using Traffic::LaneRandom;

namespace
{
using Hex = std::uint32_t;
using HexColours = ColoursByPart<Hex>;

template <std::size_t size>
using Palette = std::array<Hex, size>;

constexpr auto skins = Palette<11> {0xe9b397,
                                    0xb67553,
                                    0xdca184,
                                    0xa8694a,
                                    0x75432e,
                                    0x895344,
                                    0xca906b,
                                    0x603927,
                                    0xe5ab90,
                                    0xdc9d78,
                                    0xc98264};

constexpr auto darkHairs = Palette<12> {0x30201b,
                                        0x3d291e,
                                        0x53352a,
                                        0x171614,
                                        0x241d19,
                                        0x342821,
                                        0x151515,
                                        0x60432b,
                                        0x201616,
                                        0x4c2d21,
                                        0x261713,
                                        0x713b28};

constexpr auto fairHairs = Palette<8> {
    0x856443, 0x976d44, 0x6f4a2f, 0xc29968, 0x6a3b2a, 0xb27d47, 0x925535, 0xaa875f};

constexpr auto coatCloths = Palette<16> {0x28303b,
                                         0x5a5d58,
                                         0x28262b,
                                         0xc8c5b8,
                                         0x2a2c32,
                                         0x2a3538,
                                         0x353a44,
                                         0x183544,
                                         0x6b443a,
                                         0x232831,
                                         0x474642,
                                         0x393537,
                                         0x586456,
                                         0x16181c,
                                         0x233c52,
                                         0x232735};

constexpr auto lightTops = Palette<14> {0xeee6da,
                                        0xe7dfcc,
                                        0x999896,
                                        0x25466b,
                                        0xc08f7c,
                                        0x26272a,
                                        0xe2d9c4,
                                        0x283642,
                                        0x4e695f,
                                        0x7e2d26,
                                        0xe2c7b1,
                                        0x978480,
                                        0x1f3c32,
                                        0x285682};

constexpr auto khakis = Palette<8> {
    0xac9166, 0x4e534a, 0x98765d, 0x75634e, 0xc2ab8c, 0xb48c62, 0x313b41, 0x18232b};

constexpr auto plainTrousers = Palette<13> {0x21232b,
                                            0x345271,
                                            0x425e7c,
                                            0x1a283c,
                                            0x77848a,
                                            0x182337,
                                            0x29282b,
                                            0x252b39,
                                            0x1e2127,
                                            0x23222a,
                                            0x1e2025,
                                            0x626462,
                                            0x3e4e57};

constexpr auto leathers = Palette<7> {
    0x352923, 0x1d1918, 0x19191b, 0x201e1e, 0x7b4b32, 0x4b3028, 0x39271f};

constexpr auto plainShoes =
    Palette<5> {0xece7d9, 0x222123, 0xbeb8aa, 0xe5ddd2, 0x323131};

constexpr auto accents = Palette<12> {0x8b583b,
                                      0x682833,
                                      0xaf3928,
                                      0x2d3b46,
                                      0x254144,
                                      0x384660,
                                      0x2e495f,
                                      0x948360,
                                      0xb88c62,
                                      0x2d2722,
                                      0x292528,
                                      0x24232b};

constexpr auto bags = Palette<8> {
    0xe5d8c3, 0xeee9df, 0xd5bd8d, 0x49312c, 0xbba687, 0x262733, 0x867064, 0x655446};

constexpr auto knits = Palette<16> {0x8b392c,
                                    0x889499,
                                    0x435a44,
                                    0x476f77,
                                    0xb18c53,
                                    0x826171,
                                    0x5f7798,
                                    0xe3dbd0,
                                    0x9c524d,
                                    0x324355,
                                    0x455058,
                                    0xbdab8d,
                                    0x83948a,
                                    0x582736,
                                    0x274347,
                                    0x354978};

struct SkirtSet
{
    Hex jacket = 0;
    Hex skirt = 0;
    Hex blouse = 0;
    Hex boots = 0;
};

constexpr auto skirtSets =
    std::array<SkirtSet, 16> {{{0x385080, 0xb57452, 0xeee6d3, 0x5c3826},
                               {0x822e45, 0x414451, 0xcac4b9, 0x281b1f},
                               {0xb69770, 0x2d4741, 0x702739, 0x70432d},
                               {0xe1d9c8, 0x823444, 0x313844, 0x2e2324},
                               {0x474f5e, 0x242638, 0xc29043, 0x24262b},
                               {0x39323a, 0xb75854, 0xe7c7bd, 0x572f2e},
                               {0x859988, 0x302e3b, 0xecdcc8, 0x48382c},
                               {0x476885, 0xd1a464, 0xf5eddb, 0x805134},
                               {0x683d5c, 0x43536b, 0xdcc0c7, 0x322333},
                               {0x9b412d, 0x302c2e, 0x9aa39a, 0x452625},
                               {0x282c37, 0x807973, 0xeee4d9, 0x25222c},
                               {0x24515a, 0x927a6b, 0xbfb7ae, 0x29201e},
                               {0xbd8852, 0x66343a, 0xf2decb, 0x542f26},
                               {0x4f4036, 0xbcb6ab, 0x8e5146, 0x562f24},
                               {0xb8c0cc, 0x424a5d, 0x283038, 0x292834},
                               {0x364431, 0x75685f, 0xecc7a7, 0x352a20}}};

struct BackpackSet
{
    Hex pullover = 0;
    Hex backpack = 0;
};

constexpr auto backpackSets = std::array<BackpackSet, 16> {{{0x42444d, 0xb86c3a},
                                                            {0x6f2937, 0x3b4757},
                                                            {0x2b3540, 0xb49765},
                                                            {0xb2accc, 0xa33832},
                                                            {0x374c67, 0x2e2b2a},
                                                            {0xaf5934, 0x2b4646},
                                                            {0x758472, 0x603326},
                                                            {0xe2ded3, 0x325378},
                                                            {0x223639, 0x515244},
                                                            {0x929aa3, 0x733840},
                                                            {0xcf9844, 0x2c3243},
                                                            {0x5a5267, 0x1e242a},
                                                            {0x3e3736, 0x4d6678},
                                                            {0x488288, 0x263135},
                                                            {0x262831, 0x842e2d},
                                                            {0x81413b, 0xada483}}};

constexpr auto casualTops = Palette<16> {0xd4c8ae,
                                         0x314e68,
                                         0xb55234,
                                         0x757b82,
                                         0xe9e3d6,
                                         0x297071,
                                         0x612735,
                                         0x304137,
                                         0xa08476,
                                         0x526e92,
                                         0x843f39,
                                         0x23242c,
                                         0xc38a35,
                                         0x655573,
                                         0xbebeb0,
                                         0x20485d};

constexpr auto windbreakers = Palette<16> {0xd6ae53,
                                           0x85452c,
                                           0x735652,
                                           0x345b64,
                                           0x3c4a44,
                                           0x443841,
                                           0xc3b299,
                                           0x8c3340,
                                           0x1f3047,
                                           0xd2c8b2,
                                           0x747772,
                                           0x916645,
                                           0x554b61,
                                           0x404239,
                                           0x8e9380,
                                           0x274f43};

constexpr auto colouredTrousers = Palette<16> {0x263448,
                                               0x4a5461,
                                               0x737570,
                                               0x765947,
                                               0x374f4c,
                                               0x343037,
                                               0x3e4b5c,
                                               0x4d5565,
                                               0x627890,
                                               0x855949,
                                               0x343847,
                                               0x867967,
                                               0x31455c,
                                               0x43504a,
                                               0x54657f,
                                               0xa7957b};

constexpr auto shorts = Palette<16> {0x1d2229,
                                     0x3e6992,
                                     0x842d36,
                                     0x4a5762,
                                     0x344034,
                                     0x6c6e6e,
                                     0x1f4d58,
                                     0x2b3546,
                                     0x7e4439,
                                     0x3d4162,
                                     0x282e39,
                                     0x96948a,
                                     0x41434f,
                                     0x2e425c,
                                     0x2f3439,
                                     0x42454c};

struct ShoePair
{
    Hex upper = 0;
    Hex sole = 0;
};

constexpr auto streetShoes = std::array<ShoePair, 16> {{{0xe3dfd5, 0xbda989},
                                                        {0x385267, 0xdedacf},
                                                        {0x904536, 0xceb487},
                                                        {0xd5c9b3, 0x55493f},
                                                        {0x262831, 0xe0d6c5},
                                                        {0x434f42, 0x978367},
                                                        {0x8c8069, 0xe6e0d6},
                                                        {0x4c3440, 0x4c4240},
                                                        {0x3e4153, 0x857869},
                                                        {0xcecbc7, 0xe6daca},
                                                        {0x896446, 0x393535},
                                                        {0xb2b6b6, 0x504b41},
                                                        {0x654335, 0xdec8a6},
                                                        {0x43676e, 0xcdb999},
                                                        {0x2a2828, 0x3a3833},
                                                        {0xece7de, 0xb4ada5}}};

constexpr auto scarves = Palette<16> {0xb75938,
                                      0xf2ddaf,
                                      0x94314a,
                                      0xb59874,
                                      0x295257,
                                      0xe7c591,
                                      0x414766,
                                      0x8a413d,
                                      0xebe0ce,
                                      0xad7030,
                                      0x503052,
                                      0x8a3034,
                                      0x445647,
                                      0xb4c0cb,
                                      0xd4914a,
                                      0x436276};

constexpr auto suitCloths = Palette<8> {
    0x1d2a3d, 0x343638, 0x39383a, 0x1c2434, 0x394959, 0x4e4b45, 0x2d303c, 0x1c1c22};

constexpr auto dressShirts = Palette<4> {0xe1e5ec, 0xc4d3e6, 0xe9e4db, 0xdee4ea};

constexpr auto denimJackets = Palette<8> {
    0x395873, 0x2c415b, 0x6f818e, 0x433f3a, 0x4e6c7d, 0x262c35, 0x7c898c, 0x344248};

constexpr auto gymTops = Palette<8> {
    0xb17264, 0x2e3d46, 0x60566b, 0x355456, 0x394356, 0x702e3c, 0xe5dfda, 0x4d5d60};

constexpr auto brightTops = Palette<4> {0x9b603b, 0x932721, 0x7a913f, 0xb2914e};

constexpr auto greyHairs = Palette<8> {
    0x695e55, 0x443936, 0xb3aba0, 0x807a73, 0x464343, 0x9b8d80, 0x736d63, 0xaaa7a2};

constexpr auto auburnHairs = Palette<4> {0x683826, 0x43261d, 0x8b5935, 0x564538};
constexpr auto warmJackets = Palette<4> {0x68382a, 0x6b7354, 0x623842, 0xa07550};
constexpr auto leggings = Palette<4> {0x282f40, 0x372931, 0x273734, 0x4d464f};
constexpr auto bootSoles = Palette<4> {0x2b2524, 0x1c2025, 0x483128, 0x483429};
constexpr auto sportCoats = Palette<4> {0x695344, 0x53564f, 0x475970, 0x593840};
constexpr auto flannels = Palette<4> {0x3a3936, 0x263548, 0x4c4947, 0x363c40};

constexpr auto ties = Palette<8> {
    0x842636, 0x27515f, 0x403059, 0x9e573c, 0x203957, 0x7e2338, 0x36594b, 0x52323f};

constexpr auto briefcases = Palette<4> {0x655851, 0x414b5a, 0x27343e, 0x292831};
constexpr auto capBags = Palette<4> {0xefe5d6, 0xd6bd9a, 0xc5b397, 0x4b413b};
constexpr auto underShirts = Palette<4> {0xeee7d7, 0x26323b, 0xd5d2c8, 0xe1d3b7};

constexpr auto plainLeggings = Hex {0x191921};
constexpr auto plainDressShirt = Hex {0xe1e5ec};
constexpr auto darkSoles = Hex {0x252223};
constexpr auto lightSoles = Hex {0xc9c6bc};
constexpr auto black = Hex {0x161618};
constexpr auto cream = Hex {0xede2cb};

template <typename Item, std::size_t size>
const Item& chosenBy(std::uint32_t bits, const std::array<Item, size>& items)
{
    static_assert(std::has_single_bit(size));
    return items[bits & (size - 1)];
}

template <std::size_t size>
Hex drawFrom(const Palette<size>& palette, LaneRandom& random)
{
    return palette[(std::size_t) ((double) size * random.next())];
}

Hex drawHair(Hex skin, LaneRandom& random)
{
    constexpr auto fairestRed = 180u;
    constexpr auto fairHairShare = 0.42;

    if ((skin >> 16) > fairestRed && random.next() < fairHairShare)
        return drawFrom(fairHairs, random);

    return drawFrom(darkHairs, random);
}

bool isTeeShirt(Outfit outfit)
{
    return outfit == Outfit::ToteBag || outfit == Outfit::Shorts
           || outfit == Outfit::CapAndBag;
}

bool hasBoots(Outfit outfit)
{
    return outfit == Outfit::LongCoat || outfit == Outfit::JacketAndSkirt;
}

Hex drawTop(Outfit outfit, LaneRandom& random)
{
    if (outfit == Outfit::LongCoat)
        return drawFrom(khakis, random);

    return isTeeShirt(outfit) ? drawFrom(lightTops, random)
                              : drawFrom(coatCloths, random);
}

Hex drawTrousers(Outfit outfit, Hex top, LaneRandom& random)
{
    if (outfit == Outfit::Suit)
        return top;

    if (outfit == Outfit::GymClothes)
        return plainLeggings;

    return outfit == Outfit::JacketAndSkirt ? drawFrom(coatCloths, random)
                                            : drawFrom(plainTrousers, random);
}

HexColours drawPlainClothes(Outfit outfit, LaneRandom& random)
{
    using enum PersonPart;
    const auto isSuit = outfit == Outfit::Suit;
    const auto isDressed = isSuit || hasBoots(outfit);

    auto colours = HexColours {};
    colours[Skin] = drawFrom(skins, random);
    colours[Hair] = drawHair(colours[Skin], random);
    colours[Top] = drawTop(outfit, random);
    colours[Trousers] = drawTrousers(outfit, colours[Top], random);
    colours[Shoes] =
        isDressed ? drawFrom(leathers, random) : drawFrom(plainShoes, random);
    colours[Leather] = drawFrom(leathers, random);
    colours[Accent] = drawFrom(accents, random);
    colours[Bag] = drawFrom(bags, random);
    colours[Shirt] = isSuit ? plainDressShirt : drawFrom(lightTops, random);
    colours[Soles] = isDressed ? darkSoles : lightSoles;
    colours[Black] = black;
    colours[Cream] = cream;
    return colours;
}

void changeHair(HexColours& colours, const LookBits& bits)
{
    const auto isElderly = (bits.look & 7) == 0;
    const auto isAuburn = (bits.features >> 4 & 15) == 6;

    if (isElderly)
        colours[PersonPart::Hair] = chosenBy(bits.features >> 13, greyHairs);
    else if (isAuburn)
        colours[PersonPart::Hair] = chosenBy(bits.features >> 9, auburnHairs);
}

void changeSuit(HexColours& colours, const LookBits& bits)
{
    using enum PersonPart;
    const auto hasSportCoat = (bits.clothes >> 23 & 3) == 0;

    colours[Top] = colours[Trousers] = chosenBy(bits.look >> 16, suitCloths);
    colours[Shirt] = chosenBy(bits.look >> 21, dressShirts);
    colours[Accent] = chosenBy(bits.clothes >> 7, ties);
    colours[Bag] = chosenBy(bits.dye >> 11, briefcases);

    if (hasSportCoat)
    {
        colours[Top] = chosenBy(bits.features >> 13, sportCoats);
        colours[Trousers] = chosenBy(bits.dye >> 15, flannels);
    }
}

void changeTop(HexColours& colours, Outfit outfit, const LookBits& bits)
{
    using enum PersonPart;
    const auto isBright = (bits.look & 31) == 9;
    const auto isKnitted = (bits.dye & 7) < (outfit == Outfit::Backpack ? 5u : 3u);
    const auto shade = bits.clothes >> 15;

    if (outfit == Outfit::CapAndJacket)
        colours[Top] = chosenBy(bits.look >> 5, denimJackets);
    else if (outfit == Outfit::GymClothes)
        colours[Top] = chosenBy(bits.look >> 12, gymTops);

    if (isBright)
        colours[Top] = chosenBy(bits.look >> 10, brightTops);

    if (isKnitted)
        colours[Top] = chosenBy(bits.dye >> 3, knits);

    if (outfit == Outfit::JacketAndSkirt)
        colours[Top] = chosenBy(shade, skirtSets).jacket;
    else if (outfit == Outfit::Backpack)
        colours[Top] = chosenBy(shade, backpackSets).pullover;
    else if (outfit == Outfit::LongCoat)
        colours[Top] = chosenBy(shade, windbreakers);
    else if (outfit == Outfit::Shorts || outfit == Outfit::CapAndBag
             || (outfit == Outfit::ToteBag && bits.clothes % 3 == 0))
        colours[Top] = chosenBy(shade, casualTops);
    else if (outfit == Outfit::CapAndJacket && bits.clothes % 5 < 2)
        colours[Top] = chosenBy(bits.clothes >> 11, warmJackets);
}

void changeTrousers(HexColours& colours, Outfit outfit, const LookBits& bits)
{
    auto& trousers = colours[PersonPart::Trousers];

    if (outfit == Outfit::Shorts)
        trousers = chosenBy(bits.clothes >> 5, shorts);
    else if (outfit == Outfit::JacketAndSkirt)
        trousers = chosenBy(bits.clothes >> 15, skirtSets).skirt;
    else if (outfit == Outfit::GymClothes)
    {
        if ((bits.dye & 2) == 0)
            trousers = chosenBy(bits.dye >> 27, leggings);
    }
    else if (bits.clothes % 5 > 1)
        trousers = chosenBy(bits.clothes >> 5, colouredTrousers);
}

void changeShoesAndExtras(HexColours& colours, Outfit outfit, const LookBits& bits)
{
    using enum PersonPart;

    if (hasBoots(outfit))
    {
        colours[Accent] = chosenBy(bits.clothes >> 9, scarves);
        colours[Soles] = chosenBy(bits.features >> 11, bootSoles);
    }
    else
    {
        const auto& pair = chosenBy(bits.dye >> 5, streetShoes);
        colours[Shoes] = pair.upper;
        colours[Soles] = pair.sole;
    }

    if (outfit == Outfit::JacketAndSkirt)
    {
        const auto& set = chosenBy(bits.clothes >> 15, skirtSets);
        colours[Shirt] = set.blouse;
        colours[Shoes] = set.boots;
    }
    else if (outfit == Outfit::Backpack)
        colours[Accent] = chosenBy(bits.clothes >> 15, backpackSets).backpack;
    else if (outfit == Outfit::CapAndJacket)
        colours[Bag] = chosenBy(bits.dye >> 12, capBags);
    else if (outfit == Outfit::ToteBag || outfit == Outfit::CapAndBag)
        colours[Shirt] = chosenBy(bits.features >> 7, underShirts);
}

float linearChannel(Hex colour, int shift)
{
    const auto encoded = (float) (colour >> shift & 0xff) / 255.f;
    return encoded <= 0.04045f ? encoded / 12.92f
                               : std::pow((encoded + 0.055f) / 1.055f, 2.4f);
}

PersonColours linearColours(const HexColours& colours)
{
    auto linear = PersonColours {};

    for (auto index = 0; index < numPersonParts; ++index)
    {
        const auto part = (PersonPart) index;
        const auto colour = colours[part];
        linear[part] = {linearChannel(colour, 16),
                        linearChannel(colour, 8),
                        linearChannel(colour, 0)};
    }

    return linear;
}

// The lowest bits of a number as a part of their range, from 0 to 1.
float unitOf(std::uint32_t bits, std::uint32_t largest)
{
    return (float) (bits & largest) / (float) largest;
}

void tint(PersonColours& colours, Outfit outfit, const LookBits& bits)
{
    using enum PersonPart;

    const auto warmth = unitOf(bits.dye >> 22, 31) - 0.5f;
    const auto topShade = 0.824f + 0.364f * unitOf(bits.dye >> 7, 127);
    const auto hairShade = 0.915f + 0.247f * unitOf(bits.dye >> 17, 31);
    const auto trouserShade =
        (1.f - 0.192f * warmth) * (0.82f + 0.361f * unitOf(bits.clothes >> 19, 31));

    const auto topTint =
        topShade * Vec3 {1.f + warmth * 0.218f, 1.f, 1.f - warmth * 0.218f};
    const auto skinTint =
        Vec3 {1.f + warmth * 0.081f, 1.f + warmth * 0.034f, 1.f - warmth * 0.038f};

    colours[Skin] = colours[Skin] * skinTint;
    colours[Hair] = colours[Hair] * hairShade + Vec3 {0.0039f, 0.0032f, 0.0029f};
    colours[Top] = colours[Top] * topTint;
    colours[Trousers] = outfit == Outfit::Suit ? colours[Trousers] * topTint
                                               : colours[Trousers] * trouserShade;
}
} // namespace

LookBits LookBits::from(std::uint32_t id)
{
    auto bits = LookBits {};
    bits.look = ((id ^ (id >> 15)) + 19u) * 0x9e3779b9u;
    bits.dye = personHash(id);
    bits.features = (bits.dye ^ 0x6d7521f7u) * 0x2c1b3c6du;
    bits.clothes = ((bits.dye >> 13) ^ bits.features ^ 0x31d772a3u) * 0x85ebca6bu;
    bits.habits = (bits.features ^ 0x315817du) * 0x7feb352du;
    return bits;
}

PersonColours
    drawColours(Outfit outfit, const LookBits& bits, Traffic::LaneRandom& random)
{
    auto colours = drawPlainClothes(outfit, random);
    changeHair(colours, bits);

    if (outfit == Outfit::Suit)
        changeSuit(colours, bits);
    else
    {
        changeTop(colours, outfit, bits);
        changeTrousers(colours, outfit, bits);
        changeShoesAndExtras(colours, outfit, bits);
    }

    auto linear = linearColours(colours);
    tint(linear, outfit, bits);
    return linear;
}
} // namespace blendiny::Pedestrians
