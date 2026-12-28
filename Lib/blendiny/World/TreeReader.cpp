#include "TreeReader.h"

#include "JsonFields.h"

#include <stdexcept>

namespace blendiny::World
{
namespace
{
std::optional<float> readTrunkDiameter(const Miro::JSON& value)
{
    auto diameter = readFloat(value);

    if (diameter < 0.f)
        throw std::runtime_error("a trunk diameter is negative");

    if (diameter == 0.f)
        return {};

    return diameter;
}

int readSpecies(const Miro::JSON& value)
{
    auto species = readInt(value);

    if (species < 0 || species >= numTreeSpecies)
        throw std::runtime_error("unknown tree species " + std::to_string(species));

    return species;
}

TreeHealth readHealth(const Miro::JSON& value)
{
    auto code = readInt(value);

    if (code < (int) TreeHealth::Unknown || code > (int) TreeHealth::Good)
        throw std::runtime_error("unknown tree health " + std::to_string(code));

    return (TreeHealth) code;
}
} // namespace

Tree readTree(const Miro::JSON& row)
{
    requireLength(row, 5, "a tree row");

    auto tree = Tree {};
    tree.position = {readFloat(row[0]), readFloat(row[1])};
    tree.trunkDiameter = readTrunkDiameter(row[2]);
    tree.species = readSpecies(row[3]);
    tree.health = readHealth(row[4]);
    return tree;
}
} // namespace blendiny::World
