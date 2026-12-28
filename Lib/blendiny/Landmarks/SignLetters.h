#pragma once

#include "Landmark.h"

#include <string_view>

namespace blendiny::Landmarks
{
// A line of upright letters that stand out from a sign.
struct SignText
{
    // The capitals A, C, D, H, I, L, M, O, R, S, T, U and Y, and spaces.
    std::string_view text;

    // Of the line and of the letters' backs, as a beam's end.
    eacp::Maths::Vec3 middle = {};

    // Metres. A letter is about four fifths of the pitch wide, and a space half a
    // pitch.
    float pitch = 0.f;
    float height = 0.f;
    float stroke = 0.f;
    float depth = 0.1f;

    Shapes::SrgbColour colour;
};

void addSignText(eacp::Vector<Solid>& solids, const SignText& line);
} // namespace blendiny::Landmarks
