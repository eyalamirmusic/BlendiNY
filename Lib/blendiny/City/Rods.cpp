#include "Rods.h"

namespace blendiny::City
{
eacp::Vector<Render::Rod> rodsOf(std::span<const Landmarks::ThinBar> bars,
                                 const Landmarks::Frame& frame,
                                 float base)
{
    auto turned = [](const Landmarks::Frame& by, const Render::Vec3& local)
    {
        auto [x, z] = by.toWorld({local.x, local.z});
        return Render::Vec3 {x, local.y, z};
    };

    auto placed = [&](const Render::Vec3& local)
    { return turned(frame, local) + Render::Vec3 {0.f, base, 0.f}; };

    auto rods = eacp::Vector<Render::Rod> {};
    rods.reserve((int) bars.size());

    for (auto& bar: bars)
        rods.add({.from = placed(bar.from),
                  .to = placed(bar.to),
                  .thickness = bar.thickness,
                  .farThickness = bar.farThickness,
                  .colour = Render::Color::fromRGBA8(
                      bar.colour.red, bar.colour.green, bar.colour.blue),
                  .shape = bar.isRound ? Render::RodShape::Round
                                       : Render::RodShape::Square,
                  .facing = turned({.centre = {}, .turn = frame.turn}, bar.facing)});

    return rods;
}

eacp::Vector<Render::Rod> rodsOf(const Landmarks::Landmark& landmark,
                                 const World::Terrain& terrain)
{
    auto& frame = landmark.frame;
    auto axis = Landmarks::Frame {frame.toWorld(landmark.solidsAxis), frame.turn};

    return rodsOf(landmark.thinBars, axis, terrain.heightAt(frame.centre));
}
} // namespace blendiny::City
