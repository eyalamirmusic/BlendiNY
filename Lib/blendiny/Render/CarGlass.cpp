// Ported from Manhattan's parts/cars.js,
// Copyright (c) 2026 Blendi, under the MIT License. See THIRD_PARTY.md.

#include "CarGlass.h"

namespace blendiny::Render
{
using namespace eacp::GPU;
using Traffic::VehicleShell;

float rearCarGlassTintOf(VehicleShell shell)
{
    switch (shell)
    {
        case VehicleShell::LargeSuv:
            return 0.792f;
        case VehicleShell::PeopleCarrier:
            return 0.758f;
        case VehicleShell::TaxiSuv:
            return 0.72f;
        default:
            return 0.674f;
    }
}

Float distanceFromPaneEdge(const Float2& onPane)
{
    auto fromSides = min(onPane.x(), 1.f - onPane.x());
    auto fromEnds = min(onPane.y(), 1.f - onPane.y());
    return min(fromSides, fromEnds * 0.58f);
}

CarGlass::CarGlass(const CarGlassPoint& point)
{
    auto up = point.onPane.y();
    auto edge = distanceFromPaneEdge(point.onPane);
    auto softness = min(0.084f, 0.006f + point.edgeInPixel * 0.42f);
    auto isOutside = 1.f - point.isSeenFromInside;

    auto privacy = smoothstep(0.499f, 0.69f, point.tint);
    auto transmission = 1.f - smoothstep(0.39f, 0.69f, point.tint);
    auto printedEdge = 1.f - smoothstep(0.016f - softness, 0.016f + softness, edge);
    auto sunStrip = smoothstep(0.748f, 0.976f, up);
    auto foot = 1.f - smoothstep(0.02f, 0.269f, up);
    auto film = smoothstep(0.128f, 0.671f, up) * (1.f - sunStrip);
    auto greenLine =
        (1.f - smoothstep(0.021f, 0.049f + softness, edge)) * (1.f - printedEdge);

    auto facingOpacity = point.tint - 0.073f * (1.f - privacy) + 0.038f * privacy;
    auto plainOpacity = mix(facingOpacity, 0.946f, point.glint);
    auto shadedOpacity = mix(plainOpacity, 0.936f, sunStrip * 0.76f + foot * 0.271f);
    opacity = mix(shadedOpacity, 0.956f, printedEdge)
              * (1.f - 0.32f * point.isSeenFromInside);

    colourShare = float3(mix(0.89f, 0.62f, privacy),
                         mix(0.94f, 0.574f, privacy),
                         mix(0.96f, 0.647f, privacy))
                  * ((1.f - sunStrip * 0.68f) * (1.f - 0.76f * printedEdge));

    auto outsideShare = isOutside * (1.f - 0.77f * printedEdge);
    auto mirrored =
        (0.71f - 0.039f * transmission + 0.362f * film + 1.93f * point.glint)
        * (0.99f - 0.29f * privacy) * outsideShare;

    mirroredShare = float3(0.199f * mirrored, 0.229f * mirrored, 0.241f * mirrored);

    edgeGlow = float3(0.018f * greenLine + 0.013f * foot,
                      0.039f * greenLine + 0.016f * foot,
                      0.035f * greenLine + 0.019f * foot)
               * (transmission * outsideShare);
}
} // namespace blendiny::Render
