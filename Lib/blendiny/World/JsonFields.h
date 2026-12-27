#pragma once

#include "Points.h"

#include <blendiny/GameData/GameData.h>

#include <Miro/Json.h>

#include <map>
#include <string>
#include <string_view>

namespace blendiny::World
{
// Everything here throws std::runtime_error on malformed input.

// Each member's unparsed text by its raw key, viewing the text it came from.
using JsonMembers = std::map<std::string_view, std::string_view>;

// Finds the members of a JSON object without parsing them, so that a large one
// nobody asks for is never built.
JsonMembers splitMembers(std::string_view objectText);
Miro::JSON parseMember(const JsonMembers& members, const std::string& name);

const Miro::JSON& requireField(const Miro::JSON& object, std::string_view name);
void requireLength(const Miro::JSON& array, int length, const std::string& name);

int readInt(const Miro::JSON& value);
float readFloat(const Miro::JSON& value);
float readCentimetresAsMetres(const Miro::JSON& value);

// [x0, z0, x1, z1, ...] in centimetres.
eacp::Vector<PointXZ> readFlatCentimetrePoints(const Miro::JSON& array);
Ring readFlatCentimetreRing(const Miro::JSON& array);

// [[x0, z0], [x1, z1], ...] in metres.
Ring readMetreRing(const Miro::JSON& array);

std::string_view asText(GameData::Bytes bytes);
} // namespace blendiny::World
