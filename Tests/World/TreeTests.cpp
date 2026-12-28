#include "Common.h"

#include <blendiny/World/TileDecoder.h>

using namespace nano;
using namespace blendiny::World;

namespace TreeTests
{
Tile tileWithTree(const std::string& row)
{
    return parseTile({3, -4}, R"({"d":{"t":[)" + row + "]}}");
}

std::string errorFromTree(const std::string& row)
{
    return WorldTests::errorFrom([&] { tileWithTree(row); });
}

auto tFields = test("Trees/decodesARow") = []
{
    auto tree = tileWithTree("[-744.75,400,0.152,11,2]").trees[0];

    check(tree.position == PointXZ {-744.75f, 400.f});
    check(tree.trunkDiameter == 0.152f);
    check(tree.species == 11);
    check(tree.health == TreeHealth::Fair);
};

auto tUnsurveyed = test("Trees/aZeroDiameterIsUnknown") = []
{
    auto tree = tileWithTree("[0,0,0,0,0]").trees[0];

    check(!tree.trunkDiameter);
    check(tree.health == TreeHealth::Unknown);
};

auto tMalformed = test("Trees/malformedRowsAreErrors") = []
{
    constexpr auto prefix = "tile 3_-4: tree 0: ";
    auto withPrefix = [](const std::string& text) { return prefix + text; };

    check(errorFromTree("[0,0,0.1,1]")
          == withPrefix("a tree row has 4 elements instead of 5"));
    check(errorFromTree("[0,0,-0.1,1,3]")
          == withPrefix("a trunk diameter is negative"));
    check(errorFromTree("[0,0,0.1,129,3]")
          == withPrefix("unknown tree species 129"));
    check(errorFromTree("[0,0,0.1,-1,3]") == withPrefix("unknown tree species -1"));
    check(errorFromTree("[0,0,0.1,1,4]") == withPrefix("unknown tree health 4"));
};

auto tCrowns = test("Trees/speciesHaveCrownForms") = []
{
    constexpr auto honeylocust = 1;
    constexpr auto ginkgo = 3;
    constexpr auto londonPlane = 6;
    constexpr auto linden = 8;

    check(treeTraits(honeylocust).crown == CrownForm::OpenFan);
    check(treeTraits(ginkgo).crown == CrownForm::Upright);
    check(treeTraits(londonPlane).crown == CrownForm::Broad);
    check(treeTraits(linden).crown == CrownForm::Ordinary);
};

auto tGroups = test("Trees/speciesGroupsHaveTheirSizes") = []
{
    auto numOpenFan = 0;
    auto numUpright = 0;
    auto numBroad = 0;
    auto numCompact = 0;
    auto numReddish = 0;
    auto numEvergreen = 0;

    for (auto species = 0; species < numTreeSpecies; ++species)
    {
        auto traits = treeTraits(species);
        numOpenFan += traits.crown == CrownForm::OpenFan;
        numUpright += traits.crown == CrownForm::Upright;
        numBroad += traits.crown == CrownForm::Broad;
        numCompact += traits.isCompact;
        numReddish += traits.isReddish;
        numEvergreen += traits.isEvergreen;
    }

    check(numOpenFan == 11);
    check(numUpright == 26);
    check(numBroad == 27);
    check(numCompact == 20);
    check(numReddish == 4);
    check(numEvergreen == 18);
};

auto tTraits = test("Trees/speciesCanBeCompactReddishAndEvergreen") = []
{
    auto compactAndReddish = treeTraits(89);
    check(compactAndReddish.crown == CrownForm::Broad);
    check(compactAndReddish.isCompact);
    check(compactAndReddish.isReddish);
    check(!compactAndReddish.isEvergreen);

    auto evergreen = treeTraits(128);
    check(evergreen.crown == CrownForm::Upright);
    check(evergreen.isEvergreen);
    check(!evergreen.isCompact);
    check(!evergreen.isReddish);
};

auto tNoSpecies = test("Trees/unknownSpeciesHaveDefaultTraits") = []
{
    for (auto species: {-1, numTreeSpecies})
    {
        auto traits = treeTraits(species);
        check(traits.crown == CrownForm::Ordinary);
        check(!traits.isCompact && !traits.isReddish && !traits.isEvergreen);
    }
};
} // namespace TreeTests
