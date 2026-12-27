#include "CityPlan.h"

#include "Errors.h"
#include "JsonFields.h"

#include <eacp/Core/Utils/Strings.h>

namespace blendiny::World
{
namespace
{
int readBin(const std::string& text)
{
    if (auto bin = eacp::Strings::tryParseInt(text))
        return *bin;

    throw std::runtime_error("'" + text + "' is not a BIN");
}
} // namespace

CityPlan CityPlan::parse(std::string_view json)
{
    return withContext("city.json",
                       [&]
                       {
                           auto members = splitMembers(json);
                           auto shore = parseMember(members, "shore");
                           auto shell = parseMember(members, "shell");
                           auto streets = parseMember(members, "streets");
                           auto plan = CityPlan {};

                           for (auto& ring: shore.asArray())
                               plan.shoreline.add(readMetreRing(ring));

                           for (auto& [name, ring]: shell.asObject())
                           {
                               auto bin = readBin(name);
                               plan.sohoFootprints[bin] = readMetreRing(ring);
                           }

                           for (auto& name: streets.asArray())
                               plan.streetNames.add(name.asString());

                           return plan;
                       });
}

CityPlan CityPlan::embedded()
{
    return parse(asText(GameData::get("data/city.json")));
}
} // namespace blendiny::World
