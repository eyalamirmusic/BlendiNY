#pragma once

#include "Facade.h"

#include <eacp/Core/Maths/Maths.h>
#include <eacp/GPU/GPU.h>

#include <array>

namespace blendiny::Render
{
// Metres of opening passed on the way from 0 to `distance`, past repeats of
// `pitch` that each open from `start` for `size`.
eacp::GPU::Float openLengthBefore(const eacp::GPU::Float& distance,
                                  const eacp::GPU::Float& pitch,
                                  const eacp::GPU::Float& start,
                                  const eacp::GPU::Float& size);

// A stretch of the wall to average over: the pixel, widened to whole repeats as it
// outgrows one, because only whole repeats average to the same value everywhere.
struct FilterSpan
{
    FilterSpan(const eacp::GPU::Float& centre,
               const eacp::GPU::Float& pixel,
               const eacp::GPU::Float& pitch,
               const eacp::GPU::Float& wallLength);

    // Of a function that gives the length passed on the way from 0.
    template <typename LengthBefore>
    auto average(const LengthBefore& lengthBefore) const
    {
        return (lengthBefore(from + length) - lengthBefore(from)) / length;
    }

    eacp::GPU::Float from;
    eacp::GPU::Float length;
};

// The bays, and the storeys, that a pixel averages over.
FilterSpan spanAcross(const FacadeLayout& layout, const FacadePlace& place);
FilterSpan spanUpwards(const FacadeLayout& layout, const FacadePlace& place);

// The storeys whose windows and trim a pixel averages over.
struct DrawnStoreys
{
    // From the foot of the pixel's own storey. `up` is measured as FacadePlace::up
    // is, and limited to these storeys.
    eacp::GPU::Float fromFoot(const eacp::GPU::Float& up) const;

    eacp::GPU::Float lowest;
    eacp::GPU::Float highest;
    eacp::GPU::Float foot;
};

DrawnStoreys drawnStoreys(const FacadeLayout& layout, const FacadePlace& place);

// From 0 while the pixel is much smaller than its bay or its storey, to 1 once it is
// about as large.
eacp::GPU::Float outgrowsBay(const FacadeLayout& layout, const FacadePlace& place);
eacp::GPU::Float outgrowsStorey(const FacadePlace& place);

// The value of a building type, from a table by BuildingRecord::type.
eacp::GPU::Float valueOfType(const eacp::GPU::UInt& type,
                             const std::array<float, 10>& values);

eacp::GPU::Float3 selectColour(const eacp::GPU::Bool& condition,
                               const eacp::Maths::Vec3& whenTrue,
                               const eacp::Maths::Vec3& whenFalse);
} // namespace blendiny::Render
