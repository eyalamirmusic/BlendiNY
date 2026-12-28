#include <blendiny/Shapes/BuildingLook.h>
#include <blendiny/Shapes/SohoBuildings.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Base64.h>
#include <eacp/Core/Utils/Strings.h>

#include <NanoTest/NanoTest.h>

#include <set>
#include <stdexcept>
#include <string>

namespace BuildingLookTests
{
using namespace nano;
using namespace blendiny::Shapes;
using blendiny::World::Building;
using blendiny::World::TileArchive;

// BIN 5 has tint 9 with all other bits set, BIN 305 has none, BIN 306 has tint 0.
const auto threeStyles =
    std::string {"\x05\xe9\xff\xff\xac\x02\x1f\x00\x00\x01\x00\x00\x00", 13};

StyleTable makeStyles()
{
    return StyleTable {eacp::Base64::encode(threeStyles)};
}

Building makeBuilding(int bin, int type, int paletteVariant)
{
    auto building = Building {};
    building.bin = bin;
    building.type = type;
    building.paletteVariant = paletteVariant;
    return building;
}

std::string errorFromTable(std::string_view base64)
{
    try
    {
        StyleTable {base64};
    }
    catch (const std::runtime_error& error)
    {
        return error.what();
    }

    return {};
}

bool failsWith(std::string_view expectedPart, std::string_view tableBytes)
{
    auto error = errorFromTable(eacp::Base64::encode(tableBytes));
    return eacp::Strings::contains(error, expectedPart);
}

auto tStyles = test("BuildingLook/styleTableAddsUpItsBinSteps") = []
{
    auto styles = makeStyles();

    check(styles.size() == 3);
    check(styles.tintOf(5) == 9);
    check(!styles.tintOf(305));
    check(styles.tintOf(306) == 0);
    check(!styles.tintOf(6));
};

auto tBadStyles = test("BuildingLook/damagedStyleTablesAreErrors") = []
{
    check(errorFromTable("*") == "the style table is not valid base64");
    check(failsWith("inside an entry", {threeStyles.data(), 12}));
    check(failsWith("inside an entry", "\x85"));
    check(failsWith("oversized", "\xff\xff\xff\xff\x01"));
    check(failsWith("oversized", "\xff\xff\xff\x7f\x01\x01\x01"));
};

auto tSeed = test("BuildingLook/seedIsTheLowPartOfTheBin") = []
{ check(lookOf(makeBuilding(1000874, 0, 0), makeStyles()).seed == 17834); };

auto tEnvelopeTint = test("BuildingLook/envelopeReplacesTypeAndTint") = []
{
    auto stylesOfAnEnvelope =
        StyleTable {eacp::Base64::encode("\xec\x84\x3d\x03\x01\x01")};
    check(stylesOfAnEnvelope.tintOf(1000044) == 3);

    auto look = lookOf(makeBuilding(1000044, 7, 29), stylesOfAnEnvelope);
    check(look.type == 4);
    check(look.tint == 18);
};

auto tVariantTint = test("BuildingLook/modernTypesIgnoreTheStyleTable") = []
{
    for (auto type: {6, 7, 9})
        check(lookOf(makeBuilding(5, type, 12), makeStyles()).tint == 12);
};

auto tStyleTint = test("BuildingLook/styleTableTintsOtherTypes") = []
{
    for (auto type: {0, 1, 2, 3, 4, 5, 8})
        check(lookOf(makeBuilding(5, type, 12), makeStyles()).tint == 9);

    check(lookOf(makeBuilding(306, 1, 12), makeStyles()).tint == 0);
};

auto tNoStyleTint = test("BuildingLook/variantIsUsedWithoutAStyledTint") = []
{
    for (auto bin: {305, 1234})
        check(lookOf(makeBuilding(bin, 1, 12), makeStyles()).tint == 12);
};

auto tFinish = test("BuildingLook/finishFollowsSeedAndTintUnlessListed") = []
{
    check(lookOf(makeBuilding(1234, 7, 29), makeStyles()).finish == 1);
    check(lookOf(makeBuilding(1000874, 7, 29), makeStyles()).finish == 0);
    check(lookOf(makeBuilding(1001163, 7, 29), makeStyles()).finish == 6);
};

auto tException = test("BuildingLook/exceptionIsARowOfExposedWalls") = []
{
    check(lookOf(makeBuilding(1234, 7, 29), makeStyles()).exception == 0);
    check(exposedWalls().size() == 4);

    for (auto& row: exposedWalls())
    {
        auto look = lookOf(makeBuilding(row.bin, 7, 29), makeStyles());
        check(look.exception > 0);
        check(exposedWalls()[look.exception - 1].bin == row.bin);
    }
};

auto tWallColour = test("BuildingLook/wallColourComesFromThePalette") = []
{
    check(wallColourOf({.type = 1, .tint = 0}) == SrgbColour {0x90, 0x4e, 0x3c});
    check(wallColourOf({.type = 1, .tint = 31}) == SrgbColour {0x86, 0x92, 0x98});
    check(wallColourOf({.type = 7, .tint = 11}) == SrgbColour {0xd2, 0xb8, 0x97});
};

auto tCoatingColour = test("BuildingLook/coatedCurtainWallsArePaintedMetal") = []
{
    check(wallColourOf({.type = 7, .tint = 0}) == SrgbColour {0x56, 0x58, 0x59});
    check(wallColourOf({.type = 7, .tint = 10}) == SrgbColour {0x41, 0x45, 0x4a});
};

auto tSoho = test("BuildingLook/sohoTypeFollowsTheMaterial") = []
{
    auto building = makeBuilding(1007232, 8, 17);
    building.material = "Cast Iron";
    check(sohoLookOf(building)
          == BuildingLook {.seed = 24192, .type = 3, .tint = 17, .finish = 3});

    building.material = "Brick";
    check(sohoLookOf(building).type == 0);
};

auto tEmbeddedSoho = test("BuildingLook/embeddedSohoHasBothTypes") = []
{
    using namespace blendiny::World;

    auto types = std::set<int> {};

    for (auto& building: sohoBuildings(Soho::embedded(), CityPlan::embedded()))
    {
        auto look = sohoLookOf(building);
        types.insert(look.type);
        check(look.tint >= 0 && look.tint < 24);
    }

    check(types == std::set {0, 3});
};

auto tWholeCity = test("BuildingLook/embeddedStylesRetintTheCity") = []
{
    auto styles = StyleTable::embedded();
    check(styles.size() == 13422);

    auto numRetintedByTable = 0;
    auto numRetintedByTableOrEnvelope = 0;
    auto exceptions = std::set<int> {};

    for (auto& tile: TileArchive::embedded().loadAll())
    {
        for (auto& building: tile.buildings)
        {
            auto look = lookOf(building, styles);
            auto variant = building.paletteVariant;
            auto tableTint = styles.tintOf(building.bin).value_or(variant);

            if (tableTint != variant && !std::set {6, 7, 9}.contains(building.type))
                ++numRetintedByTable;

            if (look.tint != variant)
                ++numRetintedByTableOrEnvelope;

            exceptions.insert(look.exception);

            check(look.seed >= 0 && look.seed < 65536);
            check(look.type >= 0 && look.type < 10);
            check(look.tint >= 0 && look.tint < 32);
            check(look.finish >= 0 && look.finish < 8);
        }
    }

    // The 28 envelopes include two buildings that the table would retint.
    check(numRetintedByTable == 10897);
    check(numRetintedByTableOrEnvelope == 10897 - 2 + 28);
    check(exceptions == std::set {0, 1, 2, 3, 4});
};
} // namespace BuildingLookTests
