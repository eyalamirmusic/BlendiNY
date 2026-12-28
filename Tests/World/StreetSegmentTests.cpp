#include "Common.h"

#include <blendiny/World/TileDecoder.h>

using namespace nano;
using namespace blendiny::World;

namespace StreetSegmentTests
{
Tile tileWithStreet(const std::string& row)
{
    return parseTile({3, -4}, R"({"r":[)" + row + "]}");
}

TravelDirection directionFrom(const std::string& code)
{
    return tileWithStreet("[0,0,1,1,0,52,1," + code + "]").streets[0].direction;
}

std::string errorFromStreet(const std::string& row)
{
    return WorldTests::errorFrom([&] { tileWithStreet(row); });
}

auto tFields = test("Streets/decodesARow") = []
{
    auto street = tileWithStreet("[-6301,4599,-7127,4984,12,52,9,1]").streets[0];

    check(street.start == PointXZ {-630.1f, 459.9f});
    check(street.end == PointXZ {-712.7f, 498.4f});
    check(street.street == 12);
    check(street.halfWidth == 5.2f);
    check(street.roadClass == RoadClass::Ramp);
    check(street.direction == TravelDirection::StartToEnd);
};

auto tDirections = test("Streets/directionCodesFollowTheEnds") = []
{
    check(directionFrom("0") == TravelDirection::BothWays);
    check(directionFrom("1") == TravelDirection::StartToEnd);
    check(directionFrom("-1") == TravelDirection::EndToStart);
};

auto tMalformed = test("Streets/malformedRowsAreErrors") = []
{
    constexpr auto prefix = "tile 3_-4: street 0: ";
    auto withPrefix = [](const std::string& text) { return prefix + text; };

    check(errorFromStreet("[0,0,1,1,0,52,1]")
          == withPrefix("a street row has 7 elements instead of 8"));
    check(errorFromStreet("[0,0,1,1,-1,52,1,0]")
          == withPrefix("street index -1 is negative"));
    check(errorFromStreet("[0,0,1,1,0,52,1,2]")
          == withPrefix("unknown travel direction 2"));

    for (auto code: {"0", "5", "11"})
        check(errorFromStreet("[0,0,1,1,0,52," + std::string {code} + ",0]")
              == withPrefix("unknown road class " + std::string {code}));
};
} // namespace StreetSegmentTests
