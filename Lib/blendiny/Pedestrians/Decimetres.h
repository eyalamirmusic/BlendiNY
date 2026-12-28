#pragma once

#include <cmath>

namespace blendiny::Pedestrians
{
// The city's sidewalks are given in whole decimetres. Equal ones give equal metres.
inline int toDecimetres(float metres)
{
    return (int) std::lround((double) metres * 10.0);
}

inline double toMetres(int decimetres)
{
    return decimetres / 10.0;
}
} // namespace blendiny::Pedestrians
