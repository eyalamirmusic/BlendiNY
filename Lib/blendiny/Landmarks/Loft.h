#pragma once

#include <blendiny/Shapes/BuildingLook.h>

#include <eacp/Core/Maths/Vec.h>

#include <optional>

namespace blendiny::Landmarks
{
// A smooth surface through rows of points. Seen from its outside, every row runs to
// the right and the next one lies above it.
struct Loft
{
    struct Point
    {
        // As a beam's end.
        eacp::Maths::Vec3 at {};

        // In place of the solid's.
        std::optional<Shapes::SrgbColour> colour {};
    };

    int numRows() const
    {
        return pointsPerRow > 0 ? points.size() / pointsPerRow : 0;
    }

    // Row after row. A row may lie in a single place, as at the pole of a ball. One
    // that is given twice makes a sharp edge.
    eacp::Vector<Point> points {};
    int pointsPerRow = 0;

    // The last point of a row joins its first, which is not repeated.
    bool rowsAreRings = false;

    // Closes the first and the last ring with flat ends in the solid's colour, spread
    // from the middle of the ring.
    bool hasCaps = false;

    // Otherwise the surface is only seen from its outside.
    bool isTwoSided = false;
};
} // namespace blendiny::Landmarks
