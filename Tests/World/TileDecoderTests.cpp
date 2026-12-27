#include "Common.h"

#include <blendiny/World/TileArchive.h>
#include <blendiny/World/TileDecoder.h>

using namespace nano;
using namespace blendiny::World;

namespace TileDecoderTests
{
struct LayerCounts
{
    bool operator==(const LayerCounts&) const = default;

    int surface = 0;
    int points = 0;
    int triangles = 0;
    int skirtEdges = 0;
};

LayerCounts countsOf(const GroundLayer& layer)
{
    return {layer.surface,
            layer.points.size(),
            layer.triangleIndices.size() / 3,
            layer.skirtIndices.size() / 2};
}

std::string errorFromTile(const std::string& json)
{
    return WorldTests::errorFrom([&] { parseTile({3, -4}, json); });
}

std::string errorFromLayer(const std::string& layer)
{
    return errorFromTile(R"({"g":[)" + layer + R"(],"d":null})");
}

std::string buildingRow(const std::string& outline, const std::string& edges)
{
    return R"({"b":[[1,2,3,4,5,6,7,8,"","",)" + outline + "," + edges
           + R"(,[],"","",0,null]],"g":null})";
}

auto tGround = test("TileDecoder/decodesGroundLayers") = []
{
    auto tile = TileArchive::embedded().load({-5, 2});
    auto counts = eacp::Vector<LayerCounts> {};

    for (auto& layer: tile.ground)
        counts.add(countsOf(layer));

    check(tile.key == TileKey {-5, 2});
    check(counts
          == eacp::Vector<LayerCounts> {{2, 5, 3, 1},
                                        {0, 186, 184, 0},
                                        {1, 304, 285, 201},
                                        {11, 29, 25, 16},
                                        {5, 15, 13, 9},
                                        {8, 28, 24, 15}});
    check(tile.ground[0].points[1] == PointXZ {0.f, 135.45f});
};

auto tBuildings = test("TileDecoder/decodesBuildings") = []
{
    auto tile = TileArchive::embedded().load({-5, 2});
    check(tile.buildings.size() == 14);

    auto& building = tile.buildings[0];
    check(building.bin == 1002905);
    check(building.height == 14.38f);
    check(building.groundStoreyHeight == 4.39f);
    check(building.floors == 4);
    check(building.type == 1);
    check(building.paletteVariant == 8);
    check(building.yearBuilt == 1930);
    check(building.landUse == 4);
    check(building.buildingClass == "S4");
    check(building.address == "435 Washington Street");
    check(building.outline
          == Ring {{-674.16f, 345.87f},
                   {-670.86f, 352.91f},
                   {-659.50f, 347.59f},
                   {-662.79f, 340.54f}});
    check(building.edgeStreets == eacp::Vector<int> {211, -2, -1, -2});
    check(building.holes.empty());
    check(!building.roofSurvey);
};

auto tRoofSurvey = test("TileDecoder/decodesRoofSurveys") = []
{
    auto tile = TileArchive::embedded().load({-5, 2});

    for (auto& building: tile.buildings)
    {
        if (building.bin != 1087172)
            continue;

        check(building.roofSurvey.has_value());

        auto& sections = *building.roofSurvey;
        check(sections.size() == 4);
        check(sections[1].start == 24.6f);
        check(sections[1].top == 41.3f);
        check(sections[1].outline.size() == 7);
        check(sections[1].holes.empty());
        return;
    }

    check(false);
};

auto tOptionalMembers = test("TileDecoder/buildingsAndGroundCanBeAbsent") = []
{
    auto tile = parseTile({0, 0}, R"({"r":[{"b":"}]\""}],"g":null,"d":null})");

    check(tile.buildings.empty());
    check(tile.ground.empty());
};

auto tBadLayers = test("TileDecoder/malformedGroundIsAnError") = []
{
    constexpr auto prefix = "tile 3_-4: ground layer 0: ";
    auto withPrefix = [](const std::string& text) { return prefix + text; };

    check(errorFromLayer("[0,[0,0,1,0,0,1],[0,1,2],[0,1]]").empty());

    check(errorFromLayer("[0,[0,0,1,0,0,1],[0,1,3],[]]")
          == withPrefix("point index 3 is out of range for 3 points"));
    check(errorFromLayer("[0,[0,0,1,0,0,1],[],[-1,0]]")
          == withPrefix("point index -1 is out of range for 3 points"));
    check(errorFromLayer("[0,[0,0,1,0,0,1],[0,1],[]]")
          == withPrefix("an index list ends inside an element"));
    check(errorFromLayer("[0,[0,0,1],[],[]]")
          == withPrefix("a point list has an odd number of coordinates"));
    check(errorFromLayer("[12,[],[],[]]") == withPrefix("unknown surface code 12"));
    check(errorFromLayer("[0,[],[]]")
          == withPrefix("a ground layer has 3 elements instead of 4"));
};

auto tBadBuildings = test("TileDecoder/malformedBuildingsAreErrors") = []
{
    constexpr auto prefix = "tile 3_-4: building 0: ";
    auto withPrefix = [](const std::string& text) { return prefix + text; };

    check(errorFromTile(buildingRow("[0,0,1,0,0,1]", "[-1,-1,-1]")).empty());

    check(errorFromTile(buildingRow("[0,0,1,0,0,1]", "[-1]"))
          == withPrefix("the edge list has 1 elements instead of 3"));
    check(errorFromTile(buildingRow("[0,0,1,0]", "[-1,-1]"))
          == withPrefix("a ring has fewer than 3 points"));
    check(errorFromTile(R"({"b":[[1,2]],"g":null})")
          == withPrefix("a building row has 2 elements instead of 17"));
    check(errorFromTile(buildingRow("7", "[]")).starts_with(prefix));
};

auto tTruncatedJson = test("TileDecoder/truncatedJsonIsAnError") = []
{
    auto json = buildingRow("[0,0,1,0,0,1]", "[-1,-1,-1]");

    for (auto length = std::size_t {0}; length < json.size(); ++length)
        check(errorFromTile(json.substr(0, length)).starts_with("tile 3_-4: "));
};
} // namespace TileDecoderTests
