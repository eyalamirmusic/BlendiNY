#pragma once

#include <eacp/Core/Maths/Vec.h>
#include <eacp/Core/Utils/Containers.h>

namespace blendiny::Pedestrians
{
enum class PersonPart
{
    Skin,
    Hair,
    Top,
    Trousers,
    Shoes,
    Leather,
    Accent,
    Bag,
    Shirt,
    Soles,
    Black,
    Cream
};

constexpr auto numPersonParts = 12;

template <typename Colour>
struct ColoursByPart
{
    Colour& operator[](PersonPart part) { return values[(int) part]; }
    const Colour& operator[](PersonPart part) const { return values[(int) part]; }

    bool operator==(const ColoursByPart&) const = default;

    eacp::Array<Colour, numPersonParts> values {};
};

// Linear light, red, green and blue.
using PersonColours = ColoursByPart<eacp::Maths::Vec3>;
} // namespace blendiny::Pedestrians
