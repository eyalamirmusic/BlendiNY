#pragma once

#include <stdexcept>
#include <string>

namespace blendiny::World
{
// Runs `work`, prefixing any std::runtime_error it throws with `context`.
template <typename Work>
auto withContext(const std::string& context, Work&& work)
{
    try
    {
        return work();
    }
    catch (const std::runtime_error& error)
    {
        throw std::runtime_error(context + ": " + error.what());
    }
}
} // namespace blendiny::World
