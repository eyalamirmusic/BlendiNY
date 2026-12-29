// Ported from cpRestore() in city/pavement.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
#include "RoadCut.h"

#include "CutCells.h"
#include "GroundNoiseTaps.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
Float2 flipped(const Float2& value)
{
    return float2(value.y(), value.x());
}
} // namespace

RoadCut::RoadCut(const Texture2D& noise,
                 const ScannedPlace& place,
                 const Float4& grain,
                 const Float4& chips)
{
    auto cellSize = float2(place.grid.x() * 0.f + cutCellWidth,
                           place.grid.x() * 0.f + cutCellLength);
    cell = floor(place.grid / cellSize);
    seed = groundCellNoise(noise, cell);
    isOpen = step(0.539f, seed.x());

    auto isTrench = smoothstep(0.765f, 0.929f, seed.x());
    auto halfSize =
        mix(float2(0.448f + 1.162f * seed.w(), 0.93f + 2.417f * seed.z()),
            float2(0.151f + 0.249f * seed.w(), 2.28f + 1.492f * seed.z()),
            isTrench);
    auto runsAlongX = seed.y() < 0.42f;
    auto extent = select(runsAlongX, flipped(halfSize), halfSize);

    auto side = 1.f - 2.f * step(0.5f, fract(seed.zw() * 19.f));
    auto room = max(cellSize - extent * 2.f - 1.124f, 0.f);
    auto centre = (cell + 0.5f) * cellSize + side * (seed.xy() - 0.5f) * room;
    fromMiddle = place.grid - centre;

    auto turn = 0.066f * seed.w() - 0.033f;
    auto at = select(runsAlongX, flipped(fromMiddle), fromMiddle);
    at = at + float2(at.y(), 0.f - at.x()) * turn;

    auto torn = smoothstep(0.52f, 0.872f, seed.w()) * (1.f - isTrench);
    auto radius = 0.012f + (0.126f + 0.204f * seed.y()) * torn;
    auto past = abs(at) - halfSize + radius;
    auto outside = length(max(past, 0.f));
    auto toEdge = min(max(past.x(), past.y()), 0.f) + outside - radius;
    auto face = sign(at)
                * select(outside > 0.0001f,
                         max(past, 0.f) / max(outside, 0.0001f),
                         step(flipped(past), past));

    auto chip =
        (0.082f + 0.142f * torn) * (grain.y() - 0.5f) + 0.059f * (chips.x() - 0.5f);
    toEdge = toEdge + chip * (0.175f + 0.836f * seed.w());

    // A narrower return to one side, where the trench had to reach a pipe.
    auto hand = sign(seed.w() - 0.497f);
    auto fromSpur = at
                    - float2(hand * 0.613f * halfSize.x(),
                             (0.42f + 0.175f * seed.y()) * halfSize.y());
    auto pastSpur = abs(fromSpur)
                    - float2(0.387f * halfSize.x() + 0.071f + 0.222f * seed.y(),
                             0.335f * halfSize.y());
    auto toSpur = max(pastSpur.x(), pastSpur.y()) + 0.369f * chip;
    auto isAtSpur = seed.z() > 0.517f && toSpur < toEdge;
    face =
        select(isAtSpur, sign(fromSpur) * step(flipped(pastSpur), pastSpur), face);
    distance = select(isAtSpur, toSpur, toEdge);

    face = face + float2(0.f - face.y(), face.x()) * turn;
    outwards = select(runsAlongX, flipped(face), face);
    pixel = max(
        (abs(dot(place.stepRight, outwards)) + abs(dot(place.stepDown, outwards)))
            * 0.5f,
        0.0008f);

    auto rimWidth = 0.013f + 0.019f * seed.y() + 0.012f * (chips.z() - 0.5f);
    fill = isOpen * (1.f - smoothstep(0.f - pixel, 0.012f + pixel, distance));
    rim = isOpen * groundLineAt(distance, rimWidth, pixel);
}
} // namespace blendiny::Render
