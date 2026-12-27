#pragma once

#include <eacp/Core/Utils/Containers.h>

namespace blendiny::World
{
// Metres on the ground plane of a right-handed, Y-up world; -z is uptown.
struct PointXZ
{
    bool operator==(const PointXZ&) const = default;

    float x = 0.f;
    float z = 0.f;
};

// Not closed: the last point joins the first.
using Ring = eacp::Vector<PointXZ>;
} // namespace blendiny::World
