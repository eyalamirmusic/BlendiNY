#pragma once

#include <blendiny/Shapes/BuildingLook.h>

#include <eacp/Core/Maths/Vec.h>

#include <optional>

namespace blendiny::Landmarks
{
// A cable, a rail or a bar of a lattice, which stays visible from afar. It has open
// ends, so they should be inside something else. City::rodsOf() makes it a rod.
struct ThinBar
{
    // As a beam's ends.
    eacp::Maths::Vec3 from {};
    eacp::Maths::Vec3 to {};

    // Metres: the diameter of a round bar, the side of a square one.
    float thickness = 0.1f;

    // In place of `thickness` from Render::rodThicknessEaseEnd on. At 0 the bar is
    // only drawn closer than that, which is right for small ones among larger ones.
    std::optional<float> farThickness {};

    Shapes::SrgbColour colour {};

    bool isRound = false;

    // Of a square bar: the direction one of its sides roughly faces.
    eacp::Maths::Vec3 facing {0.f, 1.f, 0.f};
};
} // namespace blendiny::Landmarks
