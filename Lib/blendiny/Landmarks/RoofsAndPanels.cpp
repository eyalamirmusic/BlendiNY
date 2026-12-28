#include "RoofsAndPanels.h"

#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blendiny::Landmarks
{
namespace
{
// The head runs from the right to the left.
Slab panelUnder(const Panel& panel, const eacp::Vector<Slab::Corner>& head)
{
    constexpr auto shortestPanelSide = 0.001f;

    auto slab =
        Slab {.back = panel.wall - panel.proud, .front = panel.wall + panel.proud};

    if (head.front().height - panel.foot > shortestPanelSide)
    {
        slab.outline.add({head.back().across, panel.foot});
        slab.outline.add({head.front().across, panel.foot});
    }

    for (auto& corner: head)
        slab.outline.add(corner);

    return slab;
}
} // namespace

Frustum gable(const RoofBase& base, float rise, Ridge ridge)
{
    return ridge == Ridge::across ? hip(base, rise, {base.width, 0.f})
                                  : hip(base, rise, {0.f, base.depth});
}

Frustum hip(const RoofBase& base, float rise)
{
    auto shorterSide = std::min(base.width, base.depth);
    return hip(base, rise, {base.width - shorterSide, base.depth - shorterSide});
}

Frustum hip(const RoofBase& base, float rise, World::PointXZ topSize)
{
    auto [x, bottom, z] = base.middle;

    return {.bottom = bottom,
            .top = bottom + rise,
            .lower = Towers::centredBlock({x, z}, base.width, base.depth),
            .upper = Towers::centredBlock({x, z}, topSize.x, topSize.z)};
}

Slab archedPanel(const Panel& panel)
{
    auto halfWidth = panel.width * 0.5f;
    auto arch = Arch {.halfWidth = halfWidth,
                      .top = panel.foot + panel.height,
                      .rise = panel.rise.value_or(halfWidth)};
    auto head = eacp::Vector<Slab::Corner> {};

    for (auto step = 0; step <= panel.steps; ++step)
    {
        auto share = (float) (panel.steps - 2 * step) / (float) panel.steps;
        auto [across, height] = arch.at(eacp::Maths::radians(90.f) * share);
        head.add({panel.across + across, height});
    }

    return panelUnder(panel, head);
}

Slab pointedPanel(const Panel& panel)
{
    auto halfWidth = panel.width * 0.5f;
    auto rise = panel.rise.value_or(halfWidth * std::numbers::sqrt3_v<float>);
    auto top = panel.foot + panel.height;

    // Each side is part of a circle whose centre is level with the springing.
    auto radius = (halfWidth * halfWidth + rise * rise) / (2.f * halfWidth);
    auto turnToTop = std::atan2(rise, radius - halfWidth);
    auto stepsPerSide = panel.steps / 2;

    auto cornerAt = [&](int step, float side)
    {
        auto turn = turnToTop * (float) step / (float) stepsPerSide;
        auto inwards = radius * (1.f - std::cos(turn));
        return Slab::Corner {panel.across + side * (halfWidth - inwards),
                             top - rise + radius * std::sin(turn)};
    };

    auto head = eacp::Vector<Slab::Corner> {};

    for (auto step = 0; step < stepsPerSide; ++step)
        head.add(cornerAt(step, 1.f));

    head.add({panel.across, top});

    for (auto step = stepsPerSide - 1; step >= 0; --step)
        head.add(cornerAt(step, -1.f));

    return panelUnder(panel, head);
}

Sweep mouldingAround(const ArchMoulding& moulding)
{
    constexpr auto inTheWall = -0.1f;

    auto sweep = Sweep {.section = {{0.f, inTheWall, {}},
                                    {0.f, moulding.proud, {}},
                                    {moulding.width, moulding.proud, {}},
                                    {moulding.width, inTheWall, {}}},
                        .path = {}};

    auto addStation = [&](float degrees, float height)
    {
        auto turn = eacp::Maths::radians(degrees);
        auto away = eacp::Maths::Vec3 {std::cos(turn), std::sin(turn), 0.f};
        auto middle = eacp::Maths::Vec3 {0.f, height, moulding.wall};
        sweep.path.add({middle + away * moulding.radius, away, {0.f, 0.f, 1.f}});
    };

    auto hasSides = moulding.foot < moulding.springing;

    if (hasSides)
        addStation(180.f, moulding.foot);

    for (auto step = 0; step <= moulding.steps; ++step)
        addStation(180.f - 180.f * (float) step / (float) moulding.steps,
                   moulding.springing);

    if (hasSides)
        addStation(0.f, moulding.foot);

    return sweep;
}
} // namespace blendiny::Landmarks
