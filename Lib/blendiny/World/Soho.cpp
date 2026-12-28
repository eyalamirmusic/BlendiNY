#include "Soho.h"

#include "Errors.h"
#include "JsonFields.h"

#include <eacp/Core/Utils/Strings.h>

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

eacp::Vector<SohoStreet> readStreets(const JsonMembers& members,
                                     const std::string& centresName,
                                     const std::string& halfWidthsName)
{
    auto centres = parseMember(members, centresName);
    auto halfWidths = parseMember(members, halfWidthsName);
    auto numStreets = centres.asArray().size();
    requireLength(halfWidths, numStreets, "'" + halfWidthsName + "'");

    auto streets = eacp::Vector<SohoStreet> {};

    for (auto index = 0; index < numStreets; ++index)
        streets.add({readFloat(centres[index]), readFloat(halfWidths[index])});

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
                                        readStreets(members, "X", "W"),
                                        readStreets(members, "Z", "H")};
                       });
}

Soho Soho::embedded()
{
    return parse(asText(GameData::get("data/soho.json")));
}
} // namespace blendiny::World
