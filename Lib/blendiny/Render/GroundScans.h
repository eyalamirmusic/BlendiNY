#pragma once

#include "GroundTextures.h"

#include <EACPModelsBlocks/Program/ComposedProgram.h>

namespace blendiny::Render
{
// A place on the street grid in metres, and how far it moves from one pixel to the
// next. Make the steps outside any branch.
struct ScannedPlace
{
    eacp::GPU::Float2 grid;
    eacp::GPU::Float2 stepRight;
    eacp::GPU::Float2 stepDown;
};

// The size of a pixel on the ground, in metres.
struct ScanFootprint
{
    explicit ScanFootprint(const ScannedPlace& place);

    // The whole width of its short side.
    eacp::GPU::Float shortest;

    // Half as wide as a pixel, along its long side and between the two.
    eacp::GPU::Float longest;
    eacp::GPU::Float average;
};

// How strongly normals tilt, from 1 up close down to 0.29.
eacp::GPU::Float reliefShareOf(const ScannedPlace& place);

// The scans of asphalt, concrete and grass as a member of any ComposedProgram: visit
// it twice from reflectMembers(). Bind it with ShaderProgram::bindTextures(). Its
// address must not change.
//
// Colours are factors that average 1, but for asphalt's up to 1.08 up close. They are
// exactly 1 until show() and where a pixel is too large for the scans' repeats to go
// unnoticed.
class GroundScans
{
public:
    GroundScans();

    void visit(eacp::GPU::ShaderVisitor& visitor);

    // The textures of grass, which use the sampler of visit(). See
    // GroundPatterns::visitWithoutSamplers().
    void visitWithoutSamplers(eacp::GPU::ShaderVisitor& visitor);

    // The textures must outlive every later draw. Ignored when not valid.
    void show(const GroundTextures& textures);

    // `turnedShare`, from 0 to 1, mixes in a second, turned copy that hides the
    // repeats. `speckle` averages 0 and picks out single stones.
    eacp::GPU::Float3 asphalt(const ScannedPlace& place,
                              const eacp::GPU::Float& turnedShare,
                              const eacp::GPU::Float& speckle) const;

    // Along the grid's x and y, to add to a normal of length 1.
    eacp::GPU::Float2 asphaltTilt(const ScannedPlace& place) const;

    // Every slab shows its own part of the scan, chosen by `slabSeed`.
    eacp::GPU::Float3 flags(const ScannedPlace& place,
                            const eacp::GPU::Float4& slabSeed) const;

    eacp::GPU::Float3 land(const ScannedPlace& place) const;
    eacp::GPU::Float3 kerb(const ScannedPlace& place) const;

    // Not a factor but the linear colour of the slab, greyed, for a white tint.
    eacp::GPU::Float3 sohoStone(const ScannedPlace& place) const;

    // Not a factor either but the scan's own linear colour. It never fades.
    eacp::GPU::Float3 concrete(const ScannedPlace& place, float scansPerMetre) const;

    // `thatchShare`, from 0 to 1, mixes in a second, mirrored copy that hides the
    // repeats.
    eacp::GPU::Float3 grass(const ScannedPlace& place,
                            const eacp::GPU::Float& thatchShare) const;

    // Like asphaltTilt().
    eacp::GPU::Float2 grassTilt(const ScannedPlace& place) const;

    // GroundTextures::sampler, for textures that have none of their own.
    const eacp::GPU::SamplerBinding& sampler() const { return scanSampler; }

private:
    eacp::GPU::Float visibleShare(const ScannedPlace& place) const;
    eacp::GPU::Float2 tilt(const eacp::GPU::Texture2D& normals,
                           const ScannedPlace& place,
                           float scansPerMetre,
                           float strength,
                           float stepShare = 1.f) const;
    eacp::GPU::Float3 calmed(const eacp::GPU::Float3& colour,
                             const ScannedPlace& place) const;

    eacp::GPU::Uniform<eacp::GPU::Float> isShown;
    eacp::GPU::Uniform<eacp::GPU::SamplerBinding> scanSampler;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> linearSlab;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> linearAsphalt;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> asphaltNormals;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> linearGrass;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> grassNormals;
    eacp::GPU::Texture blank;
};
} // namespace blendiny::Render
