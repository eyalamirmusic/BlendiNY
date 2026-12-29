#include "Soho.h"

#include "Errors.h"
#include "JsonFields.h"

#include <eacp/Core/Utils/Strings.h>

#include <cmath>
#include <set>

namespace blendiny::World
{
namespace
{
SohoFront readFront(const Miro::JSON& object)
{
    auto& id = requireField(object, "id").asString();
    auto bin = eacp::Strings::tryParseInt(id);

    if (!bin)
        throw std::runtime_error("'" + id + "' is not a BIN");

    auto front = SohoFront {};
    front.bin = *bin;
    front.address = requireField(object, "address").asString();
    front.material = requireField(object, "mat").asString();
    front.position.x = readFloat(requireField(object, "x"));
    front.position.z = readFloat(requireField(object, "z"));
    front.width = readFloat(requireField(object, "w"));
    front.height = readFloat(requireField(object, "h"));
    front.depth = readFloat(requireField(object, "depth"));
    front.rotation = readFloat(requireField(object, "ry"));
    front.street = requireField(object, "street").asString();
    front.number = readInt(requireField(object, "num"));

    if (auto* date = Miro::Json::find(object.asObject(), "date"))
        front.date = date->asString();

    if (auto* floors = Miro::Json::find(object.asObject(), "floors"))
        front.floors = readFloat(*floors);

    return front;
}

eacp::Vector<SohoFront> readFronts(const JsonMembers& members,
                                   const std::string& name)
{
    auto objects = parseMember(members, name);
    auto fronts = eacp::Vector<SohoFront> {};

    for (auto& object: objects.asArray())
        fronts.add(withContext(name + " " + std::to_string(fronts.size()),
                               [&] { return readFront(object); }));

    return fronts;
}

SohoBlock readBlock(const Miro::JSON& object)
{
    constexpr auto steepestAlongZ = 0.1f;

    auto numberAt = [&](std::string_view name)
    { return readFloat(requireField(object, name)); };

    auto block = SohoBlock {};
    block.street = requireField(object, "street").asString();
    block.start = {numberAt("x"), numberAt("z")};
    block.runsAlongX = std::abs(numberAt("ry")) > steepestAlongZ;
    block.length = numberAt("length");
    block.halfWidth = numberAt("half");
    block.seed = (std::uint32_t) readInt(requireField(object, "seed"));
    block.isStone = requireField(object, "stone").asBool();
    return block;
}

eacp::Vector<SohoBlock> readBlocks(const JsonMembers& members)
{
    auto roads = parseMember(members, "roads");
    auto blocks = eacp::Vector<SohoBlock> {};

    for (auto& road: roads.asArray())
        blocks.add(withContext("road " + std::to_string(blocks.size()),
                               [&] { return readBlock(road); }));

    return blocks;
}

// The roads of soho.json call Wooster Street asphalt, but parts/street.js paves it.
std::set<std::string> readCobbledNames(const JsonMembers& members)
{
    auto roads = parseMember(members, "roads");
    auto names = std::set<std::string> {"Wooster Street"};

    for (auto& road: roads.asArray())
        if (requireField(road, "stone").asBool())
            names.insert(requireField(road, "street").asString());

    return names;
}

eacp::Vector<SohoStreet> readStreets(const JsonMembers& members,
                                     const std::string& centresName,
                                     const std::string& halfWidthsName,
                                     const std::string& streetNamesName)
{
    auto centres = parseMember(members, centresName);
    auto halfWidths = parseMember(members, halfWidthsName);
    auto numStreets = centres.asArray().size();
    requireLength(halfWidths, numStreets, "'" + halfWidthsName + "'");

    auto streetNames = parseMember(members, streetNamesName);
    requireLength(streetNames, numStreets, "'" + streetNamesName + "'");

    auto cobbledNames = readCobbledNames(members);
    auto streets = eacp::Vector<SohoStreet> {};

    for (auto index = 0; index < numStreets; ++index)
        streets.add({readFloat(centres[index]),
                     readFloat(halfWidths[index]),
                     cobbledNames.contains(streetNames[index].asString())});

    return streets;
}
} // namespace

Soho Soho::parse(std::string_view json)
{
    return withContext("soho.json",
                       [&]
                       {
                           auto members = splitMembers(json);
                           return Soho {readFronts(members, "hero"),
                                        readFronts(members, "lots"),
                                        readStreets(members, "X", "W", "streets"),
                                        readStreets(members, "Z", "H", "avenues"),
                                        readBlocks(members)};
                       });
}

Soho Soho::embedded()
{
    return parse(asText(GameData::get("data/soho.json")));
}
} // namespace blendiny::World
