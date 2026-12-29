#pragma once

#include <eacp/Core/Maths/Vec.h>
#include <eacp/Core/Utils/Containers.h>

namespace blendiny::Render
{
using LetterStroke = eacp::Vector<eacp::Maths::Vec2>;

// Lines through the middle of a letter's strokes, in a unit square that a capital
// fills, y down. Only the letters painted on roads and cast into covers have any.
eacp::Vector<LetterStroke> strokesOf(char letter);
} // namespace blendiny::Render
