#include "Common.h"

#include <blendiny/World/Soho.h>

using namespace nano;
using namespace blendiny::World;

namespace SohoTests
{
auto tEmbedded = test("Soho/readsTheEmbeddedFronts") = []
{
    auto soho = Soho::embedded();
    check(soho.heroes.size() == 54);
    check(soho.lots.size() == 343);

    auto& hero = soho.heroes[0];
    check(hero.bin == 1007280);
    check(hero.address == "464-468 Broome Street (aka 56 Greene Street)");
    check(hero.date == "1860");
    check(hero.material == "Stone");
    check(hero.floors == 5.f);
    check(hero.position == PointXZ {7.7f, -15.3f});
    check(hero.width == 30.6f);
    check(hero.height == 24.375f);
    check(hero.depth == 15.1f);
    check(WorldTests::isNear(hero.rotation, -1.570796f));

    check(!soho.heroes[1].floors);
};

auto tStreets = test("Soho/readsTheStreetTable") = []
{
    auto soho = Soho::embedded();

    check(soho.northSouthStreets.size() == 5);
    check(soho.northSouthStreets[0] == SohoStreet {-150.f, 12.2f});
    check(soho.northSouthStreets[2] == SohoStreet {0.f, 7.7f});

    check(soho.eastWestStreets.size() == 4);
    check(soho.eastWestStreets[2] == SohoStreet {10.f, 10.f});
};

auto tMalformed = test("Soho/malformedFrontsAreErrors") = []
{
    auto errorFromSoho = [](std::string_view json)
    { return WorldTests::errorFrom([&] { Soho::parse(json); }); };

    check(errorFromSoho(R"({"hero":[],"lots":[],"X":[],"W":[],"Z":[],"H":[]})")
              .empty());
    check(errorFromSoho(R"({"hero":[],"lots":[],"X":[1],"W":[],"Z":[],"H":[]})")
          == "soho.json: 'W' has 0 elements instead of 1");

    check(errorFromSoho(R"({"hero":[]})") == "soho.json: there is no 'lots' member");
    check(errorFromSoho(R"({"hero":[{"id":"7"}],"lots":[]})")
          == "soho.json: hero 0: there is no 'address' field");
    check(errorFromSoho(R"({"hero":[{"id":"x"}],"lots":[]})")
          == "soho.json: hero 0: 'x' is not a BIN");
};
} // namespace SohoTests
