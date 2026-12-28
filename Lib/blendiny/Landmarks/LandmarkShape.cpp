#include "LandmarkShape.h"

#include <blendiny/Shapes/GroundedStoreys.h>
#include <blendiny/Shapes/Rings.h>

#include <cmath>
#include <numeric>

namespace blendiny::Landmarks
{
namespace
{
using World::PointXZ;

PointXZ between(PointXZ from, PointXZ to, float proportion)
{
    return {from.x + (to.x - from.x) * proportion,
            from.z + (to.z - from.z) * proportion};
}

float kerbHeightBeside(const Shapes::BuildingMesh& mesh,
                       int wall,
                       const World::Terrain& terrain)
{
    auto& from = mesh.wallVertices[wall * 4];
    auto& to = mesh.wallVertices[wall * 4 + 1];
    auto middle = between({from.x, from.z}, {to.x, to.z}, 0.5f);

    return terrain.heightAt({middle.x + from.normalX * Shapes::kerbDistance,
                             middle.z + from.normalZ * Shapes::kerbDistance});
}

void setStoreys(Shapes::WallRecord& record, const Tier& tier, float bottom)
{
    record.floorY = bottom;
    record.rise = tier.top - tier.bottom;
    record.floors = (std::uint8_t) (tier.storeys + 1);
    record.startFloor = (std::int16_t) tier.firstStorey;
}

void setStoreys(Shapes::WallRecord& record,
                const Shapes::GroundedStoreys& storeys,
                int numStoreys)
{
    record.floorY = storeys.floorY;
    record.rise = storeys.rise;
    record.firstStorey = storeys.firstStorey;
    record.floors = (std::uint8_t) storeys.floors;
    record.startFloor = (std::int16_t) (numStoreys - storeys.floors);
}
} // namespace

PointXZ Frame::toWorld(PointXZ local) const
{
    auto cosine = std::cos(turn);
    auto sine = std::sin(turn);

    return {centre.x + local.x * cosine + local.z * sine,
            centre.z - local.x * sine + local.z * cosine};
}

eacp::Vector<float> stripWidths(float faceWidth, const eacp::Vector<int>& strips)
{
    // From districts/empire.js in Blendi's Manhattan, MIT License, Copyright (c)
    // 2026 Blendi. See THIRD_PARTY.md.
    constexpr auto stoneInWindows = 1.45f;

    auto shareOf = [](int windows) { return (float) windows + stoneInWindows; };
    auto total = 0.f;

    for (auto windows: strips)
        total += shareOf(windows);

    auto widths = eacp::Vector<float> {};

    for (auto windows: strips)
        widths.add(faceWidth * shareOf(windows) / total);

    if (widths.empty())
        widths.add(faceWidth);

    return widths;
}

LandmarkShape::LandmarkShape(const Landmark& landmarkToUse,
                             const World::Terrain& terrainToUse)
    : landmark(landmarkToUse)
    , terrain(terrainToUse)
{
    auto base = terrain.heightAt(landmark.frame.centre);

    for (auto& tier: landmark.tiers)
        looks.add({tier.look, tier.wallColour});

    for (auto index = 0; index < landmark.tiers.size(); ++index)
    {
        auto& tier = landmark.tiers[index];
        auto& prism = prisms.create();
        prism.bottom = base + tier.bottom;
        prism.top = base + tier.top;
        prism.standsOnGround = tier.bottom == 0.f;
        sides.create();

        if (tier.topOutline.empty())
            addOutline(index);
        else
            addTriangles(index);
    }
}

void LandmarkShape::addOutline(int tierIndex)
{
    auto& tier = landmark.tiers[tierIndex];

    for (auto index = 0; index < tier.outline.size(); ++index)
    {
        auto from = tier.outline[index];
        auto to = tier.outline[(index + 1) % tier.outline.size()];
        auto& face = tier.faces[index];
        auto look = lookOf(tierIndex, face);
        auto width = std::hypot(to.x - from.x, to.z - from.z);
        auto widths = stripWidths(width, face.strips);
        auto along = 0.f;

        for (auto strip = 0; strip < widths.size(); ++strip)
        {
            prisms[tierIndex].outline.add(
                landmark.frame.toWorld(between(from, to, along / width)));
            sides[tierIndex].add(
                {face.frontage, face.strips.empty() ? 0 : face.strips[strip], look});
            along += widths[strip];
        }
    }
}

void LandmarkShape::addTriangles(int tierIndex)
{
    auto& tier = landmark.tiers[tierIndex];
    auto& prism = prisms[tierIndex];

    for (auto point: tier.outline)
        prism.outline.add(landmark.frame.toWorld(point));

    for (auto point: tier.topOutline)
        prism.topOutline.add(landmark.frame.toWorld(point));

    for (auto& face: tier.faces)
        sides[tierIndex].add({face.frontage, 0, lookOf(tierIndex, face)});
}

int LandmarkShape::lookOf(int tierIndex, const Face& face)
{
    auto look = looks[tierIndex];

    if (face.look)
        look = {*face.look, Shapes::wallColourOf(*face.look)};
    else if (face.finish && *face.finish != look.walls.finish)
        look.walls.finish = *face.finish;
    else
        return tierIndex;

    for (auto index = landmark.tiers.size(); index < looks.size(); ++index)
        if (looks[index].walls == look.walls && looks[index].colour == look.colour)
            return index;

    looks.add(look);
    return looks.size() - 1;
}

void LandmarkShape::addTo(Shapes::BuildingMesh& mesh,
                          eacp::Vector<Shapes::WallRecord>& records,
                          std::uint32_t firstBuilding) const
{
    auto firstPart = mesh.numParts;
    Shapes::addBuilding(mesh, prisms, terrain);

    auto part = firstPart;
    auto column = 0;

    for (auto index = records.size(); index < mesh.walls.size(); ++index)
    {
        auto& wall = mesh.walls[index];

        if (wall.part != part)
        {
            part = wall.part;
            column = 0;
        }

        auto tierIndex = (int) (wall.part - firstPart);
        auto& tier = landmark.tiers[tierIndex];
        auto& prism = prisms[tierIndex];
        auto& side = sides[tierIndex][wall.edge];

        auto record = Shapes::WallRecord {};
        record.building = firstBuilding + (std::uint32_t) side.look;
        record.width = wall.width;
        record.frontage = side.frontage;
        record.startColumn = (std::uint16_t) column;
        record.elevation = (std::uint32_t) side.stripWindows;

        if (prism.standsOnGround)
        {
            auto storeys = Shapes::GroundedStoreys {prism.bottom,
                                                    prism.top - prism.bottom,
                                                    tier.groundStoreyHeight,
                                                    tier.storeys};

            if (side.frontage == Shapes::Frontage::street)
                storeys.startAtKerb(kerbHeightBeside(mesh, index, terrain));

            setStoreys(record, storeys, tier.storeys);
        }
        else
        {
            setStoreys(record, tier, prism.bottom);
        }

        records.add(record);
        column += Shapes::numColumnsAcross(wall.width);
    }
}
} // namespace blendiny::Landmarks
