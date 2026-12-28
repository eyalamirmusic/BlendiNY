#include "Common.h"

#include <blendiny/World/TileDecoder.h>

using namespace nano;
using namespace blendiny::World;

namespace SidewalkSectionTests
{
Tile tileWithSection(const std::string& row)
{
    return parseTile({3, -4}, R"({"d":{"p":[)" + row + "]}}");
}

std::string errorFromSection(const std::string& row)
{
    return WorldTests::errorFrom([&] { tileWithSection(row); });
}

bool isNearPoint(PointXZ point, PointXZ expected)
{
    return WorldTests::isNear(point.x, expected.x)
           && WorldTests::isNear(point.z, expected.z);
}

auto tFields = test("Sidewalks/decodesARow") = []
{
    auto section =
        tileWithSection("[-712.8,427,7426,25,-314,-141,68,141,-69]").sidewalks[0];

    check(section.route == 7426);
    check(section.start == 2.5f);
    check(section.routeLength == 31.4f);
    check(!section.isLoop);
    check(section.path.size() == 2);
    check(isNearPoint(section.path[0], {-726.9f, 433.8f}));
    check(isNearPoint(section.path[1], {-698.7f, 420.1f}));
};

auto tLoops = test("Sidewalks/aPositiveLengthIsALoop") = []
{
    auto section = tileWithSection("[0,0,5,0,400,0,0,100,0,100,100]").sidewalks[0];

    check(section.isLoop);
    check(section.routeLength == 40.f);
    check(section.path.size() == 3);
};

auto tMalformed = test("Sidewalks/malformedRowsAreErrors") = []
{
    constexpr auto prefix = "tile 3_-4: sidewalk section 0: ";
    auto withPrefix = [](const std::string& text) { return prefix + text; };

    check(errorFromSection("[]") == withPrefix("a sidewalk row has 0 elements"));
    check(errorFromSection("[0,0,5,0,400,0,0]")
          == withPrefix("a sidewalk row has 7 elements"));
    check(errorFromSection("[0,0,5,0,400,0,0,100,0,100]")
          == withPrefix("a sidewalk row has 10 elements"));
    check(errorFromSection("[0,0,5,0,0,0,0,100,0]")
          == withPrefix("a sidewalk route has no length"));
};
} // namespace SidewalkSectionTests
