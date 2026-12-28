#include "Common.h"

#include <blendiny/World/TileDecoder.h>

using namespace nano;
using namespace blendiny::World;

namespace AmenityTests
{
Tile tileWithAmenity(const std::string& row)
{
    return parseTile({3, -4}, R"({"d":{"a":[)" + row + "]}}");
}

std::string errorFromAmenity(const std::string& row)
{
    return WorldTests::errorFrom([&] { tileWithAmenity(row); });
}

auto tFields = test("Amenities/decodesARow") = []
{
    auto tile = tileWithAmenity(R"([-1451.88,-12529.5,"tennis",-1.5,12,23.5,3])");
    check(tile.amenities.size() == 1);

    auto& amenity = tile.amenities[0];
    check(amenity.kind == AmenityKind::TennisCourt);
    check(amenity.position == PointXZ {-1451.88f, -12529.5f});
    check(amenity.yaw == -1.5f);
    check(amenity.width == 12.f);
    check(amenity.depth == 23.5f);
    check(amenity.flags == 3);
};

auto tMalformed = test("Amenities/malformedRowsAreErrors") = []
{
    auto withPrefix = [](const std::string& text)
    { return "tile 3_-4: amenity 0: " + text; };

    check(errorFromAmenity(R"([0,0,"pool",0,9,9])")
          == withPrefix("an amenity row has 6 elements instead of 7"));
    check(errorFromAmenity(R"([0,0,"cricket",0,9,9,0])")
          == withPrefix("unknown amenity kind 'cricket'"));
    check(errorFromAmenity(R"([0,0,"tennis",0,9,9,4])")
          == withPrefix("unknown amenity flags 4"));
    check(errorFromAmenity(R"([0,0,5,0,9,9,0])").starts_with(withPrefix("")));
};
} // namespace AmenityTests
