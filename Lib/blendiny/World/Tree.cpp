#include "Tree.h"

#include <array>

namespace blendiny::World
{
namespace
{
using TraitsTable = std::array<TreeTraits, numTreeSpecies>;

// The species groups are from city/trees.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr TraitsTable makeTraitsTable()
{
    auto table = TraitsTable {};

    for (auto species: {1, 5, 15, 19, 22, 24, 50, 51, 53, 62, 84})
        table[species].crown = CrownForm::OpenFan;

    for (auto species:
         {3,   29,  33,  41,  42,  43,  49,  56,  67,  85,  88,  100, 102,
          104, 107, 109, 110, 112, 113, 114, 115, 118, 120, 126, 127, 128})
        table[species].crown = CrownForm::Upright;

    for (auto species: {4,  6,  11, 12, 16, 20, 21, 23, 25, 26, 28, 30,  31, 36,
                        44, 45, 54, 59, 60, 64, 69, 70, 79, 89, 91, 101, 103})
        table[species].crown = CrownForm::Broad;

    for (auto species: {13, 18, 27, 34, 37, 39, 48, 52,  57,  66,
                        74, 80, 82, 89, 94, 95, 99, 106, 111, 123})
        table[species].isCompact = true;

    for (auto species: {34, 39, 89, 103})
        table[species].isReddish = true;

    for (auto species: {56,
                        67,
                        72,
                        85,
                        102,
                        104,
                        107,
                        109,
                        110,
                        112,
                        113,
                        114,
                        115,
                        118,
                        120,
                        126,
                        127,
                        128})
        table[species].isEvergreen = true;

    return table;
}

constexpr auto traitsTable = makeTraitsTable();
} // namespace

TreeTraits treeTraits(int species)
{
    if (species < 0 || species >= numTreeSpecies)
        return {};

    return traitsTable[species];
}
} // namespace blendiny::World
