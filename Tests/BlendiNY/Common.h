#pragma once

#include <LoadedCity.h>

#include <memory>

// Loaded once for all tests of a run, because it is slow.
inline const std::shared_ptr<const LoadedCity>& city()
{
    static const auto shared = LoadedCity::embedded();
    return shared;
}
