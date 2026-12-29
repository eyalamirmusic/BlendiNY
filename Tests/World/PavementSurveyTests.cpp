#include "Common.h"

#include <blendiny/World/PavementSurvey.h>

#include <algorithm>
#include <initializer_list>

using namespace nano;
using namespace blendiny;
using namespace blendiny::World;

namespace PavementSurveyTests
{
constexpr auto pointsPerRow = 17;

struct SurveyedTile
{
    TileKey key;

    // Of its first point. Each next one is one higher.
    int first = 0;
};

eacp::Vector<std::uint8_t> recordsOf(std::initializer_list<SurveyedTile> tiles)
{
    constexpr auto unreadBytes = 37;
    auto records = eacp::Vector<std::uint8_t> {'W', 'R', '0', '2'};

    for (auto& tile: tiles)
    {
        auto key = (tile.key.j + 128) * 64 + tile.key.i + 32;
        records.add((std::uint8_t) key);
        records.add((std::uint8_t) (key >> 8));

        for (auto point = 0; point < pointsPerRow * pointsPerRow; ++point)
            records.add((std::uint8_t) (tile.first + point));

        records.resize(records.size() + unreadBytes);
    }

    return records;
}

PavementSurvey surveyOf(const eacp::Vector<std::uint8_t>& records)
{
    return PavementSurvey::parse({records.data(), records.size()});
}

auto tPoints = test("PavementSurvey/pointsLieInTheirTiles") = []
{
    auto survey = surveyOf(recordsOf({{{-5, 2}, 0}, {{-3, 3}, 40}}));

    check(survey.origin == PointXZ {-800.f, 320.f});
    check(survey.columns == 3 * 16 + 1);
    check(survey.rows == 2 * 16 + 1);

    check(survey.at(0, 0) == 0);
    check(survey.at(3, 2) == 2 * pointsPerRow + 3);
    check(survey.at(32, 16) == 40);
    check(survey.at(37, 17) == 40 + pointsPerRow + 5);

    check(survey.at(20, 5) == PavementSurvey::unsurveyed);
    check(survey.at(-1, 0) == PavementSurvey::unsurveyed);
    check(survey.at(0, 33) == PavementSurvey::unsurveyed);
};

auto tErrors = test("PavementSurvey/refusesOtherFiles") = []
{
    auto errorFromRecords = [](const eacp::Vector<std::uint8_t>& records)
    { return WorldTests::errorFrom([&] { surveyOf(records); }); };

    auto good = recordsOf({{{0, 0}, 0}});
    auto cut = good;
    cut.resize(cut.size() - 1);
    auto other = good;
    other[0] = 'X';

    check(errorFromRecords(good).empty());
    check(!errorFromRecords(cut).empty());
    check(!errorFromRecords(other).empty());
    check(!errorFromRecords({}).empty());
};

auto tEmbedded = test("PavementSurvey/coversTheCity") = []
{
    auto survey = PavementSurvey::embedded();

    check(survey.origin == PointXZ {-24.f * 160.f, -118.f * 160.f});
    check(survey.columns == 42 * 16 + 1);
    check(survey.rows == 135 * 16 + 1);

    auto [least, most] = std::ranges::minmax(survey.ageAndWear);
    check(least < 0x20);
    check(most > 0xe0);
};
} // namespace PavementSurveyTests
