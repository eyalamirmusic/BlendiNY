#include "GameData.h"

#include <ResEmbed/ResEmbed.h>

#include <stdexcept>

namespace blendiny::GameData
{
Bytes get(const std::string& name)
{
    auto resource = ResEmbed::get(name, "BlendiNYGameData");

    if (!resource)
        throw std::runtime_error("no game data named '" + name
                                 + "' is embedded in this build");

    return {resource.data(), resource.size()};
}
} // namespace blendiny::GameData
