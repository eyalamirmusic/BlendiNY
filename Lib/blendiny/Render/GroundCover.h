#pragma once

#include "Mesh.h"

namespace blendiny::Render
{
// What MeshVertex::colour carries in its alpha: the pattern the shader lays over
// the vertex's own colour. Up to Curb, the values are those of World::Surface.
enum class GroundCover : std::uint8_t
{
    Asphalt = 0,
    Flags = 1,
    Land = 2,
    Park = 3,
    Trail = 4,
    Stone = 5,
    Water = 6,
    Playing = 7,
    Turf = 8,
    Sand = 9,
    Rail = 10,
    Curb = 11,

    // The granite along a sidewalk's edge, for a kerb that runs mostly along the
    // street grid's x or its z. Coloured as the sidewalk it lies on.
    KerbTopAlongX = 12,
    KerbTopAlongZ = 13,

    // The road beside a kerb, coloured as the road. See gutterAt().
    GutterAtKerb = 100,
    GutterAtFarSide = 200,

    // The upright side of a stone at SoHo's kerbs, which addSohoKerbFace() makes.
    // Coloured with the tint of its stone.
    SohoKerbFace = 244,

    // SoHo's sidewalks, where sohoStoneOver() says. Coloured with their tint, which is
    // far paler than the stone it gives. SohoStone has no joints and lies under the
    // slabs of the other four, which addSohoSlab() makes.
    SohoStone = 245,
    SohoGranite = 246,
    SohoBluestone = 247,
    SohoCement = 248,
    SohoKerbStone = 249,

    // The granite road of SoHo, where Cobbles says. Coloured with its average, which
    // shows until the textures are there.
    Cobbles = 250,

    // No ground: shiny metal of the vertex's colour, as on a landmark's crown. It
    // mirrors the open sky, so it is not for the streets.
    Metal = 254,

    None = 255
};

// Metres from the kerb to the far side of the gutter.
constexpr auto gutterWidth = 0.417f;

// For LightUniforms::sunHighlight(). Without a cover, that of a roof.
constexpr float roughnessOf(GroundCover cover)
{
    switch (cover)
    {
        case GroundCover::Park:
        case GroundCover::Turf:
            return 0.92f;

        case GroundCover::Stone:
        case GroundCover::Curb:
        case GroundCover::KerbTopAlongX:
        case GroundCover::KerbTopAlongZ:
            return 0.8f;

        case GroundCover::Metal:
            return 0.289f;

        case GroundCover::None:
            return 0.84f;

        default:
            return 0.81f;
    }
}

Color covered(const Color& srgb, GroundCover cover);

// The one cover that varies across a triangle.
Color gutterAt(const Color& srgb, float metresFromKerb);
} // namespace blendiny::Render
