#pragma once

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
// Texels along each side of every ground scan but the normals of asphalt and grass.
// All of them repeat.
constexpr auto groundScanSize = 1024;
constexpr auto asphaltNormalsSize = 512;
constexpr auto grassNormalsSize = 512;

// The scans of cobbles, concrete, asphalt and grass, and the iron covers of the city's
// roads, with every smaller level. A scan's rows start at the bottom of the picture, so
// the original's coordinates fit as they are.
struct GroundTextureLevels
{
    // Slow, but safe to call from any thread. Throws std::runtime_error when a
    // scan cannot be decoded.
    static GroundTextureLevels embedded();

    // Bytes are sRGB, averaged in linear light.
    eacp::GPU::MipChain srgbCobbles;
    eacp::GPU::MipChain srgbSlab;
    eacp::GPU::MipChain srgbAsphalt;
    eacp::GPU::MipChain srgbGrass;

    // Bytes are plain numbers, averaged as they are.
    eacp::GPU::MipChain asphaltNormals;
    eacp::GPU::MipChain grassNormals;
    eacp::GPU::MipChain cobbleNormals;
    eacp::GPU::MipChain cobbleProfile;

    // From cityCastingLevels().
    eacp::GPU::MipChain cityCastings;
};

// Main thread only.
struct GroundTextures
{
    explicit GroundTextures(const GroundTextureLevels& levels);

    bool isValid() const;

    // Colours whose samples come out in linear light: do not decode them again.
    eacp::GPU::Texture linearCobbles;
    eacp::GPU::Texture linearSlab;
    eacp::GPU::Texture linearAsphalt;
    eacp::GPU::Texture linearGrass;

    // Along u, along v and out of the ground, each from 0 to 1 for -1 to 1.
    eacp::GPU::Texture asphaltNormals;
    eacp::GPU::Texture grassNormals;
    eacp::GPU::Texture cobbleNormals;

    // Red is ambient occlusion, green roughness and blue height, from 0 to 1.
    eacp::GPU::Texture cobbleProfile;

    // See cityCastingBytes(). Its first row is the top of the lettering.
    eacp::GPU::Texture cityCastings;

    // Repeats, for views along the ground.
    eacp::GPU::Sampler sampler;
};
} // namespace blendiny::Render
