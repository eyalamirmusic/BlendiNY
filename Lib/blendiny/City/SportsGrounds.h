#pragma once

#include <blendiny/Landmarks/Landmark.h>
#include <blendiny/Render/RoadPaintMesh.h>
#include <blendiny/Render/Rod.h>
#include <blendiny/Render/StreetObjectRenderer.h>
#include <blendiny/World/Terrain.h>
#include <blendiny/World/Tile.h>

namespace blendiny::City
{
// A tile's courts, sports fields and playgrounds, without what streetFurnitureOf()
// makes of them.
struct SportsGrounds
{
    // The courts and fields themselves, and the walls of handball courts. It lies on
    // the ground's own surfaces, a few centimetres higher.
    Render::Mesh surfaces;

    Render::RoadPaintMesh lines;

    // Fences, nets and goals.
    eacp::Vector<Render::Rod> rods;
};

SportsGrounds sportsGroundsOf(const World::Tile& tile,
                              const World::Terrain& terrain);

// Basketball hoops, park benches, and what children play on.
eacp::Vector<Render::StreetObject> sportsObjectsOf(const World::Amenity& amenity,
                                                   const World::Terrain& terrain);

// Upright and in the way of people and cars, in the space of the amenity's frame.
struct SolidBlock
{
    float x = 0.f;
    float z = 0.f;
    float width = 0.f;
    float depth = 0.f;
};

Landmarks::Frame frameOf(const World::Amenity& amenity);

eacp::Vector<SolidBlock> solidBlocksOf(const World::Amenity& amenity);
} // namespace blendiny::City
