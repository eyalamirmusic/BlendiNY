#pragma once

#include "Landmark.h"

namespace blendiny::Landmarks
{
// The parts of a face from end to end, each with one strip of windows at its
// middle. They add up to the width of the face.
eacp::Vector<float> stripWidths(float faceWidth, const eacp::Vector<int>& strips);

// A landmark's tiers in world space, cut so that every wall of the mesh has one
// strip of windows at most.
struct LandmarkShape
{
    struct Side
    {
        Shapes::Frontage frontage = Shapes::Frontage::openSide;
        int stripWindows = 0;

        // Into `looks`.
        int look = 0;
    };

    struct Look
    {
        Shapes::BuildingLook walls;
        Shapes::SrgbColour colour;
    };

    LandmarkShape(const Landmark& landmarkToUse, const World::Terrain& terrainToUse);

    // Adds a wall record for every wall. Those with look n belong to the building
    // record `firstBuilding + n`.
    void addTo(Shapes::BuildingMesh& mesh,
               eacp::Vector<Shapes::WallRecord>& records,
               std::uint32_t firstBuilding) const;

    const Landmark& landmark;
    const World::Terrain& terrain;

    // One per tier.
    eacp::Vector<Shapes::Prism> prisms;

    // Per tier, one per edge of its prism.
    eacp::Vector<eacp::Vector<Side>> sides;

    // One per tier, followed by those of the faces with walls of their own.
    eacp::Vector<Look> looks;

private:
    void addOutline(int tierIndex);
    void addTriangles(int tierIndex);
    int lookOf(int tierIndex, const Face& face);
};
} // namespace blendiny::Landmarks
