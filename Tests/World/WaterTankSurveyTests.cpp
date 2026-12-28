#include "Common.h"

#include <blendiny/World/WaterTankSurvey.h>

#include <array>

using namespace nano;
using namespace blendiny;

namespace WaterTankSurveyTests
{
std::string errorFromNumbers(std::string_view numbers)
{
    return WorldTests::errorFrom([&] { World::WaterTankSurvey {numbers}; });
}

auto tHandMadeTanks = test("WaterTankSurvey/eachNumberIsAStepAndACount") = []
{
    // 17, 4 and 11 in base 36.
    auto survey = World::WaterTankSurvey {" h 4\nb "};

    check(survey.numBuildings() == 3);
    check(survey.tanksOn(1000005) == 3);
    check(survey.tanksOn(1000006) == 2);
    check(survey.tanksOn(1000009) == 3);
    check(survey.tanksOn(1000007) == 0);
    check(survey.tanksOn(0) == 0);
};

auto tMalformedTanks = test("WaterTankSurvey/malformedNumbersAreErrors") = []
{
    for (auto numbers: {"4 !", "4 -4", "4 5_", "zzzzzzzzzz"})
        check(errorFromNumbers(numbers) == "the water tank list has a bad number");

    check(errorFromNumbers("zzzzz") == "the water tank list has an oversized BIN");
    check(errorFromNumbers("").empty());
};

auto tEmbeddedTanks = test("WaterTankSurvey/embeddedListIsComplete") = []
{
    constexpr auto afterLastManhattanBin = 1'100'000;

    auto survey = World::WaterTankSurvey::embedded();
    auto numWith = std::array<int, World::WaterTankSurvey::mostTanks + 1> {};

    for (auto bin = 1'000'000; bin < afterLastManhattanBin; ++bin)
        ++numWith[(std::size_t) survey.tanksOn(bin)];

    check(numWith[1] == 3698);
    check(numWith[2] == 483);
    check(numWith[3] == 190);
    check(survey.numBuildings() == 3698 + 483 + 190);
};
} // namespace WaterTankSurveyTests
