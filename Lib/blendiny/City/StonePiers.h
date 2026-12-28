#pragma once

#include <blendiny/Landmarks/Landmark.h>
#include <blendiny/Render/WallMesh.h>
#include <blendiny/Shapes/BuildingMesh.h>
#include <blendiny/Shapes/WallRecords.h>

#include <span>

namespace blendiny::City
{
// The towers of Rockefeller Center that have upright strips of stone between their
// windows.
bool hasStonePiers(int bin);

struct PieredBuilding
{
    // The building's own part of a mesh, with a record per wall and four corners.
    std::span<const Shapes::Wall> walls;
    std::span<const Shapes::WallVertex> corners;
    std::span<const Shapes::WallRecord> records;

    // One per part of the mesh.
    const eacp::Vector<Shapes::Prism>& prisms;

    Render::BuildingRecord look;
};

// What stands out from one wall. All are boxes, and slabs around the axis, which
// stands at the wall's first point with +z out of the wall and is at sea level.
struct WallStone
{
    Landmarks::Frame axis;

    // One between every two bays of windows, and one at both ends.
    eacp::Vector<Landmarks::Solid> piers;

    // Level bands that the piers end in.
    eacp::Vector<Landmarks::Solid> courses;
};

// Leaves out what other parts of the building hide.
eacp::Vector<WallStone> wallStoneOf(const PieredBuilding& building);
} // namespace blendiny::City
