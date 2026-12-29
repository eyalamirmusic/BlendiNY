#pragma once

#include "Facade.h"
#include "WallScans.h"

#include <eacp/GPU/GPU.h>

#include <optional>

namespace blendiny::Render
{
// Linear albedo of what a building's walls can be made of.
struct WallBackings
{
    eacp::GPU::Float3 masonry;

    // Of curtain walls.
    eacp::GPU::Float3 metal;

    // Of the blank walls of glass and mid-century offices.
    eacp::GPU::Float3 panels;
};

// What the wall field holds at one place on a wall.
struct WallWeathering
{
    // Multiplies the colour of masonry, trim and window frames.
    eacp::GPU::Float variation;

    // Around 0.5.
    eacp::GPU::Float brickTone;
    eacp::GPU::Float pointingTone;

    // 1 deepest in the joint.
    eacp::GPU::Float mortar;
};

// Bricks, joints and stains as a member of any ShaderProgram: load it before
// compile() and visit it from reflectMembers(). Main thread only.
class WallMaterial
{
public:
    void load();
    void visit(eacp::GPU::ShaderVisitor& visitor);

    // Of the fragment stage only, outside any branch.
    WallWeathering weatheringAt(const BuildingFields& building,
                                const FacadePlace& place) const;

    // Bricks and joints up close.
    WallScans scans;

private:
    std::optional<eacp::GPU::Texture> field;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> wallField;
    eacp::GPU::Uniform<eacp::GPU::SamplerBinding> wallFieldSampler;
};

eacp::GPU::Bool isBrick(const BuildingFields& building);

// Of the fragment stage only.
WallBackings weatheredBackings(const WallBackings& clean,
                               const BuildingFields& building,
                               const FacadePlace& place,
                               const WallWeathering& weathering);
} // namespace blendiny::Render
