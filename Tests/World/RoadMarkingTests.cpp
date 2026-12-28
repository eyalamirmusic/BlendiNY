#include "Common.h"

#include <blendiny/World/Angles.h>
#include <blendiny/World/TileDecoder.h>

using namespace nano;
using namespace blendiny::World;

namespace RoadMarkingTests
{
Tile tileWithMarking(const std::string& row)
{
    return parseTile({3, -4}, R"({"d":{"m":[)" + row + "]}}");
}

RoadMarking markingFrom(const std::string& row)
{
    return tileWithMarking(row).roadMarkings[0];
}

std::string errorFromMarking(const std::string& row)
{
    return WorldTests::errorFrom([&] { tileWithMarking(row); });
}

bool isNearPoint(PointXZ point, PointXZ expected)
{
    return WorldTests::isNear(point.x, expected.x)
           && WorldTests::isNear(point.z, expected.z);
}

auto tFields = test("RoadMarkings/decodesARow") = []
{
    auto marking = markingFrom("[-664.77,386,0,-4413,312,817,-13]");

    check(marking.type == MarkingType::Crosswalk);
    check(marking.centre == PointXZ {-664.77f, 386.f});
    check(WorldTests::isNear(marking.yaw, 3.14159f + 0.4413f));
    check(marking.length == 3.12f);
    check(marking.width == 8.17f);
    check(WorldTests::isNear(marking.skew, 0.13f));
    check(!marking.isYellow);
};

auto tBearings = test("RoadMarkings/bearingsBecomeYaws") = []
{
    auto directionOf = [](const std::string& bearing)
    {
        auto row = "[0,0,1," + bearing + ",39,486,0]";
        return localZAxis(markingFrom(row).yaw);
    };

    check(isNearPoint(directionOf("0"), {0.f, -1.f}));
    check(isNearPoint(directionOf("15708"), {1.f, 0.f}));
    check(isNearPoint(directionOf("-15708"), {-1.f, 0.f}));
    check(isNearPoint(directionOf("31415"), {0.f, 1.f}));
};

auto tSkew = test("RoadMarkings/skewShiftsBarsOnTheBearingsRightForward") = []
{
    auto marking = markingFrom("[0,0,0,0,312,1000,20]");

    // Facing uptown, the right is +x and forward is -z.
    auto metresAlongLocalX = -3.f;
    auto metresAlongLocalZ = metresAlongLocalX * marking.skew;
    auto xAxis = localXAxis(marking.yaw);
    auto zAxis = localZAxis(marking.yaw);
    auto bar = PointXZ {xAxis.x * metresAlongLocalX + zAxis.x * metresAlongLocalZ,
                        xAxis.z * metresAlongLocalX + zAxis.z * metresAlongLocalZ};

    check(isNearPoint(bar, {3.f, -0.6f}));
};

auto tColours = test("RoadMarkings/onlySomeLinesAreYellow") = []
{
    check(!markingFrom("[0,0,9,0,300,14,0]").isYellow);
    check(markingFrom("[0,0,9,0,300,14,1]").isYellow);
    check(markingFrom("[0,0,2,0,300,38,0]").isYellow);
    check(!markingFrom("[0,0,3,0,300,11,0]").isYellow);
};

auto tMalformed = test("RoadMarkings/malformedRowsAreErrors") = []
{
    constexpr auto prefix = "tile 3_-4: road marking 0: ";
    auto withPrefix = [](const std::string& text) { return prefix + text; };

    check(errorFromMarking("[0,0,1,0,39,486]")
          == withPrefix("a road marking row has 6 elements instead of 7"));
    check(errorFromMarking("[0,0,1,\"\",39,486,0]").starts_with(prefix));
    check(errorFromMarking("[0,0,9,0,300,14,2]")
          == withPrefix("unknown line colour 2"));

    for (auto type: {"-1", "8", "10"})
        check(errorFromMarking("[0,0," + std::string {type} + ",0,39,486,0]")
              == withPrefix("unknown marking type " + std::string {type}));

    check(errorFromMarking("[0,0,1,0,39,486,0],[]")
          == "tile 3_-4: road marking 1: a road marking row has 0 elements "
             "instead of 7");
};
} // namespace RoadMarkingTests
