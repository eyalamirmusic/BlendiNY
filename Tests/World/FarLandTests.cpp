#include "Common.h"

#include <blendiny/World/FarLand.h>

#include <eacp/Core/Utils/Base64.h>

#include <algorithm>

using namespace nano;
using namespace blendiny::World;

namespace FarLandTests
{
constexpr auto twoBuildings =
    "2000,500,3,20,30,40,90,5,1, 2500,-700,4,10,20,25,-45,0,0";
constexpr auto oneTreeGroup = "2100,510,3,12,9";

// What the waterfront of twoBuildings and oneTreeGroup must carry.
std::uint32_t matchingSignature()
{
    auto signature = 0x811c9dc5u;

    for (auto value: {2000, 500, 3,  20,  30, 40, 90,   5,   1, 2500, -700, 4,
                      10,   20,  25, -45, 0,  0,  2100, 510, 3, 12,   9})
        signature = (signature ^ (std::uint32_t) value) * 16777619u;

    return signature;
}

struct Bytes
{
    void add8(int value) { text += (char) value; }

    void add16(int value)
    {
        add8(value & 255);
        add8(value >> 8 & 255);
    }

    void add32(std::uint32_t value)
    {
        add16((int) (value & 0xffffu));
        add16((int) (value >> 16));
    }

    std::string text;
};

// One triangular block, which replaces the first of twoBuildings.
Bytes waterfrontBytes(std::uint32_t signature, int material = 7)
{
    auto bytes = Bytes {};
    bytes.add32(0x31574648u);
    bytes.add32(signature);
    bytes.add16(1);

    bytes.add16(1);
    bytes.add8(0b01);
    bytes.add16(1);
    bytes.add8(0);

    bytes.add16(3);
    bytes.add32(21);
    bytes.add16(1);

    bytes.add8(2 << 4 | material);
    bytes.add8(200);
    bytes.add16(-6);
    bytes.add16(50);
    bytes.add8(3);
    bytes.add8(1);

    for (auto quarterMetres: {8001, 2000, 8040, 2000, 8040, -4})
        bytes.add16(quarterMetres);

    for (auto index: {0, 1, 2})
        bytes.add8(index);

    return bytes;
}

std::string farLandJson(const std::string& land,
                        const std::string& indices,
                        const std::string& waterfront = "null")
{
    return R"({"land":[)" + land + R"(],"indices":[)" + indices
           + R"(],"buildings":[)" + twoBuildings + R"(],"trees":[)" + oneTreeGroup
           + R"(],"waterfront":)" + waterfront + "}";
}

std::string quoted(const Bytes& bytes)
{
    return '"' + eacp::Base64::encode(bytes.text) + '"';
}

std::string errorFromFarLand(const std::string& json)
{
    return WorldTests::errorFrom([&] { FarLand::parse(json); });
}

auto tFields = test("FarLand/readsLandAndBuildings") = []
{
    auto far = FarLand::parse(
        farLandJson("2000,1,500,0, 2000,-2,500,1, 2130,37,568,2", "0,1,2"));

    check(far.points.size() == 3);
    check(far.points[1]
          == FarPoint {{2000.f, 500.f}, -2.f, FarPointKind::ShoreBottom});
    check(far.points[2] == FarPoint {{2130.f, 568.f}, 37.f, FarPointKind::Relief});
    check(std::ranges::equal(far.triangleIndices, std::array {0u, 1u, 2u}));

    check(far.buildings.size() == 2);
    auto& building = far.buildings[0];
    check(building.position == PointXZ {2000.f, 500.f});
    check(building.ground == 3.f);
    check(building.height == 20.f);
    check(building.width == 30.f);
    check(building.depth == 40.f);
    check(WorldTests::isNear(building.rotation, 1.570796f));
    check(building.paint == 5);
    check(building.form == FarForm::Podium);

    check(far.waterfront.empty());
    check(far.numTreeGroups == 1);
};

auto tWaterfront = test("FarLand/theWaterfrontReplacesBuildings") = []
{
    auto far = FarLand::parse(
        farLandJson("", "", quoted(waterfrontBytes(matchingSignature()))));

    check(far.buildings.size() == 1);
    check(far.buildings[0].position == PointXZ {2500.f, -700.f});

    check(far.waterfront.size() == 1);
    auto& block = far.waterfront[0];
    check(block.material == 7);
    check(block.seed == 200);
    check(block.bottom == -1.5f);
    check(block.top == 12.5f);
    check(block.outline
          == Ring {{2000.25f, 500.f}, {2010.f, 500.f}, {2010.f, -1.f}});
};

auto tMalformed = test("FarLand/malformedFilesAreErrors") = []
{
    check(errorFromFarLand(farLandJson("", "")).empty());

    check(errorFromFarLand(R"({"land":[]})")
          == "horizon.json: there is no 'indices' member");
    check(errorFromFarLand(farLandJson("1,2,3", ""))
          == "horizon.json: 'land' ends inside a row");
    check(errorFromFarLand(farLandJson("1,2,3,9", ""))
          == "horizon.json: unknown land label 9");
    check(errorFromFarLand(farLandJson("1,2,3,0", "0,0,1"))
          == "horizon.json: there is no land point 1");
};

auto tMalformedWaterfront = test("FarLand/malformedWaterfrontsAreErrors") = []
{
    auto errorFromWaterfront = [](const Bytes& bytes)
    { return errorFromFarLand(farLandJson("", "", quoted(bytes))); };

    auto good = waterfrontBytes(matchingSignature());
    check(errorFromWaterfront(good).empty());

    check(errorFromWaterfront(waterfrontBytes(1))
          == "horizon.json: waterfront: it was made for other buildings and trees");
    check(errorFromWaterfront(waterfrontBytes(matchingSignature(), 15))
          == "horizon.json: waterfront: unknown material 15");

    auto cut = good;
    cut.text.pop_back();
    check(errorFromWaterfront(cut)
          == "horizon.json: waterfront: the data ends too soon");

    auto longer = good;
    longer.add8(0);
    check(errorFromWaterfront(longer)
          == "horizon.json: waterfront: there are bytes after the last block");

    check(errorFromFarLand(farLandJson("", "", R"("?")"))
          == "horizon.json: waterfront: it is not valid base64");
};

auto tEmbedded = test("FarLand/readsTheEmbeddedFile") = []
{
    auto far = FarLand::embedded();

    auto countKind = [&](FarPointKind kind)
    { return std::ranges::count(far.points, kind, &FarPoint::kind); };

    check(far.points.size() == 22698);
    check(countKind(FarPointKind::ShoreTop) == 5473);
    check(countKind(FarPointKind::ShoreBottom) == 5473);
    check(countKind(FarPointKind::Relief) == 11752);
    check(far.points[0]
          == FarPoint {{2357.f, -3679.f}, 1.f, FarPointKind::ShoreTop});
    check(far.triangleIndices.size() == 3 * 39750);

    // Of 12,470, 2,272 are replaced, but two of those stay.
    check(far.buildings.size() == 10200);
    check(far.numTreeGroups == 4758);

    check(far.waterfront.size() == 10059);
    auto& block = far.waterfront[0];
    check(block.outline.size() == 4);
    check(block.outline[0] == PointXZ {-1965.25f, 2243.5f});
    check(block.top == 23.f);
    check(block.material == 2);
    check(block.seed == 13);
};
} // namespace FarLandTests
