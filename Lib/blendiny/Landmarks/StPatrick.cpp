#include "StPatrick.h"

#include "LandmarkEntries.h"
#include "TierStack.h"

#include <cmath>
#include <utility>

namespace blendiny::Landmarks
{
namespace StPatrick
{
World::Ring grown(World::Ring ring, float distance)
{
    ring = Towers::wound(std::move(ring));

    auto normalAfter = [&](int corner)
    {
        auto from = ring[corner];
        auto to = ring[(corner + 1) % ring.size()];
        auto length = std::hypot(to.x - from.x, to.z - from.z);
        return World::PointXZ {(from.z - to.z) / length, (to.x - from.x) / length};
    };

    auto result = World::Ring {};

    for (auto corner = 0; corner < ring.size(); ++corner)
    {
        auto before = normalAfter((corner + ring.size() - 1) % ring.size());
        auto after = normalAfter(corner);
        auto scale = distance / (1.f + before.x * after.x + before.z * after.z);

        result.add({ring[corner].x + (before.x + after.x) * scale,
                    ring[corner].z + (before.z + after.z) * scale});
    }

    return result;
}

void addWalls(Landmark& landmark,
              const World::Ring& plan,
              float bottom,
              float top,
              Shapes::SrgbColour roof)
{
    constexpr auto limestoneTint = 17;

    auto& tier = landmark.tiers.create();
    tier.bottom = bottom;
    tier.top = top;
    tier.outline = Towers::wound(plan);
    tier.faces.resize(plan.size());
    tier.look.type = Towers::olderOfficeWalls;
    tier.look.tint = limestoneTint;
    tier.roofColour = roof;
    Towers::makeBlank(tier, stone);

    if (bottom == 0.f)
    {
        tier.groundStoreyHeight = top;
        landmark.streetWalls.add(grown(plan, buttressDepth));
    }
}

void addCourse(eacp::Vector<Solid>& solids,
               const World::Ring& plan,
               const Course& course)
{
    auto ring = grown(plan, course.proud);

    solids.add({.shape = Frustum {.bottom = course.bottom,
                                  .top = course.top,
                                  .lower = ring,
                                  .upper = ring},
                .colour = course.colour});
}

void addPlinth(eacp::Vector<Solid>& solids, const World::Ring& plan)
{
    addCourse(solids, plan, {belowTheSidewalks, 3.24f, 0.22f, dove});
    addCourse(solids, plan, {3.24f, 3.54f, 0.3f, stone});
}

Solid buttress(const ButtressPlace& place, float width, float top)
{
    constexpr auto depthInWall = 0.5f;
    constexpr auto depth = depthInWall + buttressDepth;

    auto middle = place.wall + buttressDepth - depth * 0.5f;
    return Towers::blockBetween(
        {place.across, middle}, width, depth, belowTheSidewalks, top, stone);
}

void addWindow(eacp::Vector<Solid>& solids, const Panel& window)
{
    constexpr auto frameWidth = 0.2f;
    constexpr auto glassBeforeFrame = 0.06f;

    auto frame = window;
    frame.foot -= frameWidth;
    frame.width += 2.f * frameWidth;
    frame.height += 2.5f * frameWidth;
    solids.add({.shape = pointedPanel(frame), .colour = trim});

    auto pane = window;
    pane.proud += glassBeforeFrame;
    solids.add({.shape = pointedPanel(pane), .colour = glass});
}

void addGablet(eacp::Vector<Solid>& solids, const Panel& gablet)
{
    constexpr auto thickness = 0.3f;
    constexpr auto insideTheEdge = 0.88f;
    constexpr auto stoneBeforeEdge = 0.06f;

    auto triangle = [&](float share, float back, float front)
    {
        auto halfWidth = gablet.width * 0.5f * share;

        return Slab {
            .outline = {{gablet.across - halfWidth, gablet.foot},
                        {gablet.across + halfWidth, gablet.foot},
                        {gablet.across, gablet.foot + gablet.height * share}},
            .back = back,
            .front = front};
    };

    auto front = gablet.wall + gablet.proud;
    solids.add({.shape = triangle(1.f, front - thickness, front), .colour = trim});
    solids.add(
        {.shape = triangle(insideTheEdge, front - 0.1f, front + stoneBeforeEdge),
         .colour = stone});
}

void addPinnacle(eacp::Vector<Solid>& solids,
                 const eacp::Maths::Vec3& foot,
                 float width,
                 float height)
{
    auto shaftTop = foot.y + 0.42f * height;
    auto capHeight = 0.055f * height;
    auto capWidth = 1.22f * width;
    auto axis = World::PointXZ {foot.x, foot.z};

    solids.add(Towers::blockBetween(axis, width, width, foot.y, shaftTop, stone));
    solids.add(Towers::blockBetween(
        axis, capWidth, capWidth, shaftTop, shaftTop + capHeight, trim));
    solids.add({.shape = hip({{foot.x, shaftTop + capHeight, foot.z}, width, width},
                             0.525f * height),
                .colour = trim});
}

void addCross(eacp::Vector<Solid>& solids,
              const eacp::Maths::Vec3& foot,
              float height)
{
    auto thickness = 0.095f * height;
    auto up = [&](float share)
    { return foot + eacp::Maths::Vec3 {0.f, share * height, 0.f}; };

    solids.add(
        {.shape = box(up(0.5f), {thickness, height, thickness}), .colour = bronze});
    solids.add(
        {.shape = box(up(0.68f), {0.62f * height, thickness, 1.05f * thickness}),
         .colour = bronze});
}
} // namespace StPatrick

Landmark stPatrick()
{
    auto landmark = Landmark {};
    landmark.name = "St. Patrick's Cathedral";
    landmark.bins = {1081150};
    landmark.frame = {{-350.41f, -4503.12f}, -1.50805f};

    StPatrick::addBody(landmark);
    StPatrick::addEastEnd(landmark);
    StPatrick::addFront(landmark);

    return landmark;
}
} // namespace blendiny::Landmarks
