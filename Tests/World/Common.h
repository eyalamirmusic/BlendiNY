#pragma once

#include <blendiny/World/Points.h>

#include <NanoTest/NanoTest.h>

#include <cmath>
#include <stdexcept>
#include <string>

namespace WorldTests
{
// Empty when nothing was thrown.
template <typename Work>
std::string errorFrom(Work&& work)
{
    try
    {
        work();
    }
    catch (const std::runtime_error& error)
    {
        return error.what();
    }

    return {};
}

inline bool isNear(float value, float expected, float tolerance = 0.001f)
{
    return std::abs(value - expected) <= tolerance;
}

inline int toCentimetres(float metres)
{
    return (int) std::lround(metres * 100.f);
}
} // namespace WorldTests
