#include "GameData.h"

#include <ResEmbed/ResEmbed.h>

#include <stdexcept>

namespace blendiny::GameData
{
namespace
{
constexpr auto category = "BlendiNYGameData";
} // namespace

bool contains(const std::string& name)
{
    return ResEmbed::get(name, category).isValid();
}

Bytes get(const std::string& name)
{
    auto resource = ResEmbed::get(name, category);

    if (!resource)
        throw std::runtime_error("no game data named '" + name
                                 + "' is embedded in this build");

    return {resource.data(), resource.size()};
}
} // namespace blendiny::GameData
