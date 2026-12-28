#pragma once

#include "Facade.h"

namespace blendiny::Render
{
// What the eye sees in a flat pane. The directions are unit vectors.
struct PaneSight
{
    eacp::GPU::Float3 normal;

    // From the pane to what it mirrors.
    eacp::GPU::Float3 ray;

    // The cosines of the angles between the normal and the eye, and between the ray
    // and the sun, 0 to 1.
    eacp::GPU::Float facingEye;
    eacp::GPU::Float facingSun;

    // Metres.
    eacp::GPU::Float heightAboveSea;
};

// How the glass of a building reflects. On One World Trade Center it depends on
// the pane, elsewhere it is the same all over the building.
struct GlassCoating
{
    eacp::GPU::Float3 tint;

    // Seen straight on.
    eacp::GPU::Float reflectance;

    // 1 where the glass turns dark when it mirrors the ground, else 0.
    eacp::GPU::Float mirrorsGround;
};

// The parts of a curtain wall besides its windows. Neutral for other types.
struct CurtainWallDesign
{
    // The heavy uprights that cover the glass, in metres.
    eacp::GPU::Float uprightPitch;
    eacp::GPU::Float uprightHalfWidth;

    // How much of what is behind an upright it hides, 0 to 1.
    eacp::GPU::Float uprightStrength;

    // Of the opaque glass between the windows, as a share of a window's.
    eacp::GPU::Float spandrelGloss;
};

// Of either stage. Colours are linear albedo.
PaneSight paneSightOf(const eacp::GPU::Float3& normal,
                      const eacp::GPU::Float3& towardsEye,
                      const eacp::GPU::Float3& towardsSun,
                      const eacp::GPU::Float& heightAboveSea);
GlassCoating glassCoatingOf(const BuildingFields& building, const PaneSight& pane);

// The glass of a curtain wall without fins or light frames.
eacp::GPU::Bool isFlushGlass(const eacp::GPU::UInt& finish);

CurtainWallDesign curtainWallDesignOf(const FacadeLayout& layout,
                                      const BuildingFields& building);
eacp::GPU::Float3 metalColourOf(const BuildingFields& building);
eacp::GPU::Float3 sashColourOf(const BuildingFields& building);
eacp::GPU::Float3 trimColourOf(const BuildingFields& building,
                               const eacp::GPU::Float3& palette);
eacp::GPU::Bool isOffice(const BuildingFields& building);

// The first pane of a wall, for paneRandom().
eacp::GPU::Float2 paneKeyOf(const WallFields& wall, const BuildingFields& building);

// Of the fragment stage only.

// 0 to 1 and the same for the whole pane; 0.5 where panes are too small to tell
// apart.
eacp::GPU::Float paneRandom(const eacp::GPU::Float2& firstPane,
                            const FacadeLayout& layout,
                            const FacadePlace& place);

eacp::GPU::Float3 glassRadiance(const GlassCoating& coating,
                                const eacp::GPU::Float3& interior,
                                const PaneSight& pane);

// The share of the pixel that heavy uprights hide, 0 to 1.
eacp::GPU::Float uprightCoverage(const FacadeLayout& layout,
                                 const CurtainWallDesign& design,
                                 const FacadePlace& place);

eacp::GPU::Float3 spandrelRadiance(const GlassCoating& coating,
                                   const CurtainWallDesign& design,
                                   const PaneSight& pane);

// The share of the pixel below the transom of a curtain wall's storey, where the
// glass is opaque, 0 to 1.
eacp::GPU::Float belowTransom(const FacadeLayout& layout,
                              const FacadeOpening& opening,
                              const FacadePlace& place);
} // namespace blendiny::Render
