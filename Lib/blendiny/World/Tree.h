#pragma once

#include "Points.h"

#include <optional>

namespace blendiny::World
{
// The values are Blendi's health codes.
enum class TreeHealth
{
    Unknown = 0,
    Poor = 1,
    Fair = 2,
    Good = 3
};

struct Tree
{
    // World space, exact to the centimetre once rounded.
    PointXZ position;

    // In metres, when it was surveyed.
    std::optional<float> trunkDiameter;

    // Blendi's species code, below numTreeSpecies.
    int species = 0;
    TreeHealth health = TreeHealth::Unknown;
};

constexpr auto numTreeSpecies = 129;

enum class CrownForm
{
    OpenFan,
    Ordinary,
    Upright,
    Broad
};

struct TreeTraits
{
    CrownForm crown = CrownForm::Ordinary;
    bool isCompact = false;
    bool isReddish = false;
    bool isEvergreen = false;
};

// Default traits for a code that names no species.
TreeTraits treeTraits(int species);
} // namespace blendiny::World
