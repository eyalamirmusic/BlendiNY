#pragma once

#include "Points.h"

#include <map>
#include <string>
#include <string_view>

namespace blendiny::World
{
// What applies to the whole city rather than to one tile. Points are in world
// space.
struct CityPlan
{
    // From the text of city.json. Throws std::runtime_error when malformed.
    static CityPlan parse(std::string_view json);

    // Reads 16 MB of text, so keep the result.
    static CityPlan embedded();

    eacp::Vector<Ring> shoreline;

    // By BIN: the SoHo buildings, which no tile contains.
    std::map<int, Ring> sohoFootprints;

    // What Building::edgeStreets indexes.
    eacp::Vector<std::string> streetNames;
};
} // namespace blendiny::World
