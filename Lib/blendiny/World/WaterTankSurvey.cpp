#include "WaterTankSurvey.h"

#include <blendiny/GameData/GameData.h>

#include <charconv>
#include <stdexcept>

namespace blendiny::World
{
namespace
{
constexpr auto binBeforeTheFirst = 1'000'000;
constexpr auto highestTankBin = 9'999'999;
constexpr auto tankNumberBase = 36;
constexpr auto tankNumberSeparators = std::string_view {" \n\r\t"};
} // namespace

WaterTankSurvey::WaterTankSurvey(std::string_view base36Numbers)
{
    auto bin = binBeforeTheFirst;
    auto rest = base36Numbers;

    while (true)
    {
        auto start = rest.find_first_not_of(tankNumberSeparators);

        if (start == std::string_view::npos)
            return;

        rest.remove_prefix(start);

        auto word = rest.substr(0, rest.find_first_of(tankNumberSeparators));
        auto number = 0;
        auto* wordEnd = word.data() + word.size();
        auto [end, error] =
            std::from_chars(word.data(), wordEnd, number, tankNumberBase);

        if (error != std::errc {} || end != wordEnd || number < 0)
            throw std::runtime_error("the water tank list has a bad number");

        auto binStep = number / mostTanks;

        if (binStep > highestTankBin - bin)
            throw std::runtime_error("the water tank list has an oversized BIN");

        bin += binStep;
        tanks[bin] = number % mostTanks + 1;
        rest.remove_prefix(word.size());
    }
}

WaterTankSurvey WaterTankSurvey::embedded()
{
    auto text = GameData::get("city/water-tanks.base36");

    return WaterTankSurvey {{(const char*) text.data(), (std::size_t) text.size()}};
}

int WaterTankSurvey::tanksOn(int bin) const
{
    auto found = tanks.find(bin);

    return found != tanks.end() ? found->second : 0;
}
} // namespace blendiny::World
