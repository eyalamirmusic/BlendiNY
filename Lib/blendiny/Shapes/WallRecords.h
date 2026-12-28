#pragma once

#include "BuildingMesh.h"

#include <blendiny/World/Soho.h>

#include <cstdint>

namespace blendiny::Shapes
{
// What a wall looks out on. A party wall stands against a neighbour and is blank.
enum class Frontage : std::uint8_t
{
    partyWall,
    openSide,
    street
};

// What the wall shader needs to know about one wall, laid out for a storage
// buffer. Lengths are in metres.
struct WallRecord
{
    // WallSource::buildingIndex.
    std::uint32_t building = 0;

    float width = 0.f;

    // Where the first storey starts, above sea level. The wall itself can start
    // lower.
    float floorY = 0.f;

    // From floorY to the top of the wall.
    float rise = 0.f;

    // The height of the ground storey, or 0 on a part that starts higher up.
    float firstStorey = 0.f;

    // Counts the ground storey. Where there is none, one more than the storeys.
    std::uint8_t floors = 1;

    Frontage frontage = Frontage::partyWall;
    std::uint16_t spare = 0;

    // Carries on from wall to wall around a prism.
    std::uint16_t startColumn = 0;

    // The building's storey at floorY. Negative where the ground falls away and
    // shows more storeys.
    std::int16_t startFloor = 0;

    // The number of windows in the one vertical strip at the wall's middle, or 0
    // where windows are spread evenly. At most 255; the ground storey has no strip.
    std::uint32_t elevation = 0;
};

static_assert(sizeof(WallRecord) == 32);

// By how much a wall moves the startColumn of the next one.
int numColumnsAcross(float wallWidth);

struct WallSource
{
    const World::Building& building;

    // From prismsOf(building).
    const eacp::Vector<Prism>& prisms;

    // One per edge of the building's outline.
    const eacp::Vector<Frontage>& edgeFrontages;

    // BuildingLook::type.
    int type = 0;

    std::uint32_t buildingIndex = 0;
};

eacp::Vector<Frontage> edgeFrontagesOf(const World::Building& building);

// For the buildings of sohoBuildings(), whose edges name no streets: the edges
// along a recorded front face the street and the rest are party walls. All are
// open sides when no edge runs along a front.
eacp::Vector<Frontage> sohoEdgeFrontagesOf(const World::Building& building,
                                           const World::Soho& soho);

// Call after each addBuilding, with the same prisms: adds a record for every wall
// of the mesh that has none yet.
void addWallRecords(eacp::Vector<WallRecord>& records,
                    const WallSource& source,
                    const BuildingMesh& mesh,
                    const World::Terrain& terrain);
} // namespace blendiny::Shapes
