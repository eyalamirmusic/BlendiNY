#include <blendiny/Pedestrians/PersonHash.h>
#include <blendiny/Pedestrians/PersonShape.h>

#include <eacp/Core/Maths/Constants.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <set>

using namespace nano;
using namespace blendiny::Pedestrians;

namespace PersonShapeTests
{
using eacp::Maths::nearlyEqual;

constexpr auto numPeople = 100000;

struct ExpectedBody
{
    std::uint32_t id = 0;
    Outfit outfit = Outfit::CapAndJacket;
    float scale = 0.f;
    float width = 0.f;
    float speed = 0.f;
    float stride = 0.f;
    float armSwing = 0.f;
    float startGait = 0.f;
};

void checkBody(const ExpectedBody& expected)
{
    const auto shape = PersonShape::from(expected.id);
    check(shape.outfit == expected.outfit);
    check(nearlyEqual(shape.scale, expected.scale));
    check(nearlyEqual(shape.width, expected.width));
    check(nearlyEqual(shape.speed, expected.speed));
    check(nearlyEqual(shape.stride, expected.stride));
    check(nearlyEqual(shape.armSwing, expected.armSwing));
    check(nearlyEqual(shape.startGait, expected.startGait));
}

template <typename IdOf>
double largestErrorOfOutfitShares(IdOf&& idOf)
{
    auto counts = std::array<int, numOutfits> {};

    for (auto index = 0; index < numPeople; ++index)
        ++counts[(std::size_t) PersonShape::from(idOf(index)).outfit];

    auto largest = 0.0;

    for (auto count: counts)
        largest = std::max(largest,
                           std::abs((double) count / numPeople - 1.0 / numOutfits));

    return largest;
}

auto tKnownBodies = test("PersonShape/matchesTheBodiesOfTheSpecification") = []
{
    checkBody({1608645733u,
               Outfit::GymClothes,
               0.97656f,
               0.93809f,
               1.62926f,
               1.28534f,
               0.33853f,
               0.18535f});
    checkBody({2279915285u,
               Outfit::CapAndBag,
               1.03545f,
               1.09731f,
               1.21859f,
               1.27153f,
               0.33122f,
               0.25381f});
};

auto tOutfitShares = test("PersonShape/everyOutfitIsEquallyLikely") = []
{
    // Chance alone moves a share of this many people by about 0.001.
    constexpr auto allowed = 0.003;
    check(largestErrorOfOutfitShares([](int index) { return (std::uint32_t) index; })
          < allowed);
    check(largestErrorOfOutfitShares(
              [](int index) { return personHash((std::uint32_t) index + 1); })
          < allowed);
};

auto tSameIdSamePerson = test("PersonShape/isTheSameForTheSameId") = []
{
    const auto first = PersonShape::from(77u);
    const auto second = PersonShape::from(77u);
    check(first.colours == second.colours);
    check(first.scale == second.scale);
    check(first.startGait == second.startGait);
};

auto tSizes = test("PersonShape/staysWithinTheKnownSizes") = []
{
    auto isWithin = [](float value, float least, float most)
    { return value >= least - 1.e-5f && value <= most + 1.e-5f; };

    auto numOutside = 0;

    for (auto id = 0u; id < 20000u; ++id)
    {
        const auto shape = PersonShape::from(personHash(id));
        const auto height = shape.scale * 1.791f;
        const auto isInside =
            (isSlimmer(shape.outfit) ? isWithin(height, 1.565f, 1.757f)
                                     : isWithin(height, 1.679f, 1.871f))
            && isWithin(shape.width / shape.scale, 0.842f, 1.07f)
            && isWithin(shape.stride / shape.scale, 1.228f, 1.465f)
            && isWithin(shape.armSwing, 0.26f, 0.387f)
            && isWithin(shape.startGait, 0.f, 1.f);
        numOutside += !isInside;
    }

    check(numOutside == 0);
};

auto tColours = test("PersonShape/wearsRealAndVariedColours") = []
{
    auto numUnreal = 0;
    auto tops = std::set<float> {};

    for (auto id = 0u; id < 5000u; ++id)
    {
        const auto shape = PersonShape::from(personHash(id));

        for (auto& colour: shape.colours.values)
            for (auto channel = 0; channel < 3; ++channel)
                numUnreal += !(colour[channel] > 0.f && colour[channel] < 1.2f);

        tops.insert(shape.colours[PersonPart::Top].y);
    }

    check(numUnreal == 0);
    check(tops.size() > 1000);
};

auto tBags = test("PersonShape/onlyThreeOutfitsCarryABagInTheHand") = []
{
    auto numWrong = 0;
    auto numWithBag = 0;

    for (auto id = 0u; id < 5000u; ++id)
    {
        const auto shape = PersonShape::from(personHash(id));
        const auto usualHand =
            shape.outfit == Outfit::Suit ? BagHand::Right
            : shape.outfit == Outfit::ToteBag || shape.outfit == Outfit::CapAndBag
                ? BagHand::Left
                : BagHand::None;

        numWithBag += shape.bagHand != BagHand::None;
        numWrong += shape.bagHand != BagHand::None && shape.bagHand != usualHand;
    }

    check(numWrong == 0);
    check(numWithBag > 700);
    check(numWithBag < 1400);
};
} // namespace PersonShapeTests
