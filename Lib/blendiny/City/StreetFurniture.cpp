#include "StreetFurniture.h"

#include "SportsGrounds.h"

#include <blendiny/World/Angles.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>

namespace blendiny::City
{
using Render::StreetObject;
using Render::StreetObjectShape;
using World::BenchStyle;
using World::BinStyle;
using World::Furniture;
using World::FurnitureKind;
using World::PointXZ;
using World::RackStyle;

namespace
{
// Blendi's own, so that each object looks as it does in the original.
std::uint32_t varietySeedOf(PointXZ position)
{
    const auto scaled = [](float coordinate, double scale)
    { return (std::uint32_t) (int) std::floor(coordinate * scale + 0.5); };

    return (445123u * scaled(position.x, 21.0))
           ^ (34231u * scaled(position.z, 15.0));
}

StreetObjectShape lampShapeOf(std::uint32_t seed)
{
    if (seed % 5 == 2)
        return StreetObjectShape::CurvedLamp;

    return seed % 3 == 0 ? StreetObjectShape::TallLamp : StreetObjectShape::Lamp;
}

StreetObjectShape shapeOf(BinStyle style)
{
    switch (style)
    {
        case BinStyle::WireBasket:
            return StreetObjectShape::WireBin;
        case BinStyle::LinedBasket:
            return StreetObjectShape::LinedBin;
        case BinStyle::BlueRecycling:
            return StreetObjectShape::BlueRecyclingBin;
        case BinStyle::GreenPaperRecycling:
            return StreetObjectShape::GreenRecyclingBin;
        case BinStyle::SquareCompactor:
            return StreetObjectShape::CompactorBin;
        case BinStyle::DarkRibbed:
            return StreetObjectShape::DarkRibbedBin;
        case BinStyle::GreenRibbed:
            break;
    }

    return StreetObjectShape::GreenRibbedBin;
}

std::optional<StreetObjectShape> shapeOf(const Furniture& furniture)
{
    switch (furniture.kind)
    {
        case FurnitureKind::Hydrant:
            return StreetObjectShape::Hydrant;

        case FurnitureKind::Lamp:
            return lampShapeOf(varietySeedOf(furniture.position));

        case FurnitureKind::Rack:
            return std::get<RackStyle>(furniture.detail) == RackStyle::WideHoop
                       ? StreetObjectShape::HoopRack
                       : StreetObjectShape::RingRack;

        case FurnitureKind::Bin:
            return shapeOf(std::get<BinStyle>(furniture.detail));

        case FurnitureKind::Bench:
            return std::get<BenchStyle>(furniture.detail) == BenchStyle::WithBack
                       ? StreetObjectShape::BenchWithBack
                       : StreetObjectShape::BacklessBench;

        case FurnitureKind::PhoneKiosk:
            return StreetObjectShape::PhoneKiosk;

        case FurnitureKind::BusShelter:
            return StreetObjectShape::BusShelter;

        case FurnitureKind::SubwayStairs:
            return StreetObjectShape::SubwayStairs;

        case FurnitureKind::Newsstand:
            return StreetObjectShape::Newsstand;

        case FurnitureKind::SubwayElevator:
            return StreetObjectShape::SubwayElevator;

        case FurnitureKind::Signal:
            break;
    }

    return {};
}

std::uint32_t tintOf(const Furniture& furniture)
{
    constexpr auto irons = std::array {0x404441u, 0x4e4b42u, 0x353b3au, 0x3e4143u};
    constexpr auto lampSteel = 0xb8bcbau;
    constexpr auto darkLampSteel = 0x525f5au;
    constexpr auto screens =
        std::array {0x96d4ffu, 0xffa97bu, 0xb3f6e2u, 0xf9b4ddu, 0x80b9e6u};
    constexpr auto posters = std::array {0x3c6078u, 0xb07a45u, 0x7d3f45u, 0x4f7458u};

    const auto seed = varietySeedOf(furniture.position);

    switch (furniture.kind)
    {
        case FurnitureKind::Hydrant:
            return irons[seed % irons.size()];

        case FurnitureKind::PhoneKiosk:
            return screens[seed % screens.size()];

        case FurnitureKind::BusShelter:
            return posters[seed % posters.size()];

        case FurnitureKind::SubwayStairs:
            return std::get<World::SubwayEntrance>(furniture.detail).isEntry
                       ? subwayEntryLamp
                       : subwayExitLamp;

        default:
            return seed % 7 == 1 ? darkLampSteel : lampSteel;
    }
}

// Over the object's width, and no steeper than it can stand on.
struct SlopeProbe
{
    float along(PointXZ axis) const
    {
        const auto heightAt = [&](float distance)
        {
            return terrain.heightAt(
                {position.x + axis.x * distance, position.z + axis.z * distance});
        };

        return std::clamp((heightAt(reach) - heightAt(-reach)) / (2.f * reach),
                          -steepest,
                          steepest);
    }

    const World::Terrain& terrain;
    PointXZ position;
    float reach = 1.f;
    float steepest = 0.f;
};

void leanWithTheGround(StreetObject& object,
                       const Furniture& furniture,
                       const World::Terrain& terrain)
{
    const auto across = World::localXAxis(furniture.yaw);
    const auto forward = World::localZAxis(furniture.yaw);

    if (furniture.kind == FurnitureKind::Bench)
    {
        const auto probe = SlopeProbe {terrain, furniture.position, 1.f, 0.16f};
        object.slopeAlongX = probe.along(across);
    }

    if (furniture.kind == FurnitureKind::BusShelter
        || furniture.kind == FurnitureKind::SubwayStairs)
    {
        const auto probe = SlopeProbe {terrain, furniture.position, 2.f, 0.16f};
        object.slopeAlongX = probe.along(across);
    }

    if (furniture.kind == FurnitureKind::SubwayStairs)
    {
        const auto probe = SlopeProbe {terrain, furniture.position, 0.72f, 0.16f};
        object.slopeAlongZ = probe.along(forward);
    }

    if (furniture.kind == FurnitureKind::Rack
        || furniture.kind == FurnitureKind::Bin)
    {
        const auto probe = SlopeProbe {terrain, furniture.position, 0.37f, 0.24f};
        object.slopeAlongX = probe.along(across);
        object.slopeAlongZ = probe.along(forward);
    }
}
} // namespace

eacp::Vector<eacp::Vector<StreetObject>>
    streetFurnitureOf(const eacp::Vector<World::Tile>& tiles,
                      const Movement::CollisionWorld& world)
{
    // Sorted, so that neighbours follow each other.
    auto objectsByTile = std::map<World::TileKey, eacp::Vector<StreetObject>> {};

    for (const auto& tile: tiles)
    {
        for (const auto& furniture: tile.furniture)
        {
            const auto shape = shapeOf(furniture);

            if (!shape)
                continue;

            const auto [x, z] = furniture.position;
            auto object =
                StreetObject {.shape = *shape,
                              .foot = {x, world.floorHeight(furniture.position), z},
                              .yaw = furniture.yaw,
                              .tint = tintOf(furniture)};

            leanWithTheGround(object, furniture, world.getTerrain());
            objectsByTile[tile.key].add(object);
        }

        for (const auto& amenity: tile.amenities)
            for (const auto& object: sportsObjectsOf(amenity, world.getTerrain()))
                objectsByTile[tile.key].add(object);
    }

    auto lists = eacp::Vector<eacp::Vector<StreetObject>> {};

    for (auto& [key, objects]: objectsByTile)
        lists.add(std::move(objects));

    return lists;
}
} // namespace blendiny::City
