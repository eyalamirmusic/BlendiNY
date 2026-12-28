#include "LandmarkEntries.h"

#include <array>
#include <cmath>

namespace blendiny::Landmarks
{
// The two closed kiosks on the plaza between Centre Street and the Brooklyn Bridge.
// Ported from districts/brooklynApproach.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace CityHallKiosks
{
using Shapes::SrgbColour;

// Metres from the kiosk's middle, wound as a tier's outline.
constexpr auto plan = std::to_array<World::PointXZ>({
    {1.141f, -2.18f},
    {-.378f, -2.41f},
    {-2.048f, -1.43f},
    {-2.108f, .49f},
    {-.858f, 2.33f},
    {.292f, 2.29f},
    {1.732f, 1.37f},
    {2.227f, -.465f},
});

World::Ring scaledPlan(float scale)
{
    auto ring = World::Ring {};

    for (auto [x, z]: plan)
        ring.add({x * scale, z * scale});

    return ring;
}

struct Band
{
    float bottom = 0.f;
    float lowerScale = 1.f;
    float top = 0.f;
    float upperScale = 1.f;
    SrgbColour colour;
};

constexpr auto evergreen = SrgbColour {0x25, 0x44, 0x37};
constexpr auto shadow = SrgbColour {0x17, 0x2b, 0x22};
constexpr auto patina = SrgbColour {0x46, 0x5c, 0x46};
constexpr auto awning = SrgbColour {0x63, 0x71, 0x66};

constexpr auto bands = std::to_array<Band>({
    {-.4f, 1.f, .304f, 1.f, {0x54, 0x59, 0x4c}},
    {.304f, .971f, 1.131f, .971f, patina},
    {1.131f, 1.f, 1.233f, .99f, {0x4c, 0x66, 0x50}},
    {1.233f, .974f, 2.559f, .974f, evergreen},
    {2.559f, 1.34f, 2.771f, 1.34f, awning},
    {2.771f, 1.34f, 3.108f, 1.f, awning},
    {3.108f, 1.f, 3.221f, 1.f, evergreen},
    {3.221f, 1.013f, 3.298f, 1.143f, shadow},
    {3.298f, 1.143f, 3.446f, 1.154f, evergreen},
    {3.446f, 1.162f, 3.491f, 1.14f, {0x53, 0x65, 0x52}},
    {3.491f, 1.138f, 4.353f, .132f, {0x3a, 0x56, 0x44}},
    {4.353f, .11f, 4.66f, .11f, shadow},
    {4.66f, .13f, 4.82f, .03f, {0x53, 0x65, 0x52}},
});

void addPosts(Landmark& kiosk)
{
    constexpr auto foot = 0.3f;
    constexpr auto head = 3.25f;
    constexpr auto halfWidth = 0.07f;

    for (auto [x, z]: plan)
    {
        auto ring = World::Ring {{x - halfWidth, z + halfWidth},
                                 {x + halfWidth, z + halfWidth},
                                 {x + halfWidth, z - halfWidth},
                                 {x - halfWidth, z - halfWidth}};
        kiosk.solids.add({Frustum {foot, head, ring, ring}, patina});
    }
}

// In the middle of each side, with a frame of the posts' colour.
void addShutters(Landmark& kiosk)
{
    constexpr auto bottom = 1.3f;
    constexpr auto top = 2.5f;
    constexpr auto share = 0.36f;
    constexpr auto shutter = SrgbColour {0x5a, 0x6b, 0x58};

    for (auto index = std::size_t {}; index < plan.size(); ++index)
    {
        auto from = plan[index];
        auto to = plan[(index + 1) % plan.size()];
        auto placeAt = [&](float along, float scale)
        {
            return World::PointXZ {std::lerp(from.x, to.x, along) * scale,
                                   std::lerp(from.z, to.z, along) * scale};
        };

        auto ring = World::Ring {placeAt(0.5f - share, 0.9f),
                                 placeAt(0.5f - share, 0.99f),
                                 placeAt(0.5f + share, 0.99f),
                                 placeAt(0.5f + share, 0.9f)};
        kiosk.solids.add({Frustum {bottom, top, ring, ring}, shutter});
    }
}

Landmark kioskAt(int bin, World::PointXZ middle)
{
    auto kiosk = Landmark {
        .name = "City Hall kiosk", .bins = {bin}, .frame = {.centre = middle}};

    for (auto& [bottom, lowerScale, top, upperScale, colour]: bands)
        kiosk.solids.add(
            {Frustum {bottom, top, scaledPlan(lowerScale), scaledPlan(upperScale)},
             colour});

    addPosts(kiosk);
    addShutters(kiosk);
    return kiosk;
}
} // namespace CityHallKiosks

eacp::Vector<Landmark> cityHallKiosks()
{
    return {CityHallKiosks::kioskAt(1091024, {390.7475f, 1087.80875f}),
            CityHallKiosks::kioskAt(1091025, {408.65875f, 1092.46f})};
}
} // namespace blendiny::Landmarks
