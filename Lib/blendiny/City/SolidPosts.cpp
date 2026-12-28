#include "SolidPosts.h"

#include "SportsGrounds.h"

#include <blendiny/Render/SignalInstance.h>
#include <blendiny/World/Angles.h>

#include <algorithm>
#include <cmath>

namespace blendiny::City
{
using World::Furniture;
using World::FurnitureKind;

namespace
{
constexpr auto hydrantRadius = 0.18;
constexpr auto lampRadius = 0.184;
constexpr auto binRadius = 0.325;

class PostCollector
{
public:
    void add(const Furniture& furniture)
    {
        switch (furniture.kind)
        {
            case FurnitureKind::Signal:
                return addPost(furniture, Render::SignalPost::poleRadius);

            case FurnitureKind::Hydrant:
                return addPost(furniture, hydrantRadius);

            case FurnitureKind::Lamp:
                return addPost(furniture, lampRadius);

            case FurnitureKind::Bin:
                return addPost(furniture, binRadius);

            case FurnitureKind::Bench:
                return addRow(furniture,
                              {.count = 5, .spacing = 0.44, .radius = 0.265});

            case FurnitureKind::Rack:
                return addRow(furniture,
                              {.count = 3,
                               .spacing = 0.33,
                               .radius = 0.05,
                               .stopsCars = false});

            case FurnitureKind::PhoneKiosk:
                return addBlock(furniture,
                                {.width = 0.344, .depth = 0.823, .radius = 0.172});

            case FurnitureKind::BusShelter:
                return addBusShelter(furniture);

            case FurnitureKind::SubwayStairs:
                return addBlock(furniture,
                                {.width = 4.192, .depth = 1.534, .radius = 0.256});

            case FurnitureKind::Newsstand:
                return addBlock(furniture,
                                {.width = 3.205, .depth = 1.416, .radius = 0.24});

            case FurnitureKind::SubwayElevator:
                return addBlock(furniture,
                                {.width = 2.21, .depth = 1.867, .radius = 0.24});
        }
    }

    void add(const Bridges::Bridge& bridge)
    {
        for (const auto& footprint: bridge.footprints)
        {
            const auto position =
                bridge.worldAt(footprint.offset, footprint.station);
            const auto shortestSide = std::min(footprint.width, footprint.length);

            addBlock(
                {.position = position, .yaw = bridge.frame.turn - footprint.heading},
                {.width = footprint.width,
                 .depth = footprint.length,
                 .radius = std::min(0.45, shortestSide * 0.5)});
        }
    }

    void add(const World::Amenity& amenity)
    {
        const auto frame = frameOf(amenity);

        for (const auto& block: solidBlocksOf(amenity))
            addBlock(
                {.position = frame.toWorld({block.x, block.z}), .yaw = amenity.yaw},
                {.width = block.width,
                 .depth = block.depth,
                 .radius = std::min({0.24, block.width * 0.5, block.depth * 0.5})});
    }

    void addPier(const World::Ring& ring)
    {
        constexpr auto widest = 2.0;

        if (ring.size() != 4)
            return;

        const auto alongX = ring[1].x - ring[0].x;
        const auto alongZ = ring[1].z - ring[0].z;
        const auto width = std::hypot(alongX, alongZ);
        const auto depth = std::hypot(ring[2].x - ring[1].x, ring[2].z - ring[1].z);
        const auto shortestSide = std::min(width, depth);

        if (shortestSide > widest)
            return;

        addBlock({.position = {(ring[0].x + ring[2].x) * 0.5f,
                               (ring[0].z + ring[2].z) * 0.5f},
                  .yaw = std::atan2(-alongZ, alongX)},
                 {.width = width,
                  .depth = depth,
                  .radius = std::min(0.45, shortestSide * 0.5)});
    }

    Movement::Posts collected() const { return Movement::Posts {posts}; }

private:
    // Along the furniture's own x axis, with its middle there.
    struct Row
    {
        int count = 1;
        double spacing = 0.0;
        double radius = 0.0;
        bool stopsCars = true;
    };

    void addPost(const Furniture& furniture, double radius)
    {
        addRow(furniture, {.radius = radius});
    }

    void addRow(const Furniture& furniture, const Row& row)
    {
        const auto along = World::localXAxis(furniture.yaw);

        for (auto index = 0; index < row.count; ++index)
        {
            const auto offset = row.spacing * (index - 0.5 * (row.count - 1));

            posts.add({.position = {furniture.position.x + along.x * offset,
                                    furniture.position.z + along.z * offset},
                       .radius = row.radius,
                       .stopsCars = row.stopsCars});
        }
    }

    // A box in the furniture's own space, filled with posts.
    struct Block
    {
        double x = 0.0;
        double z = 0.0;
        double width = 0.0;
        double depth = 0.0;
        double radius = 0.0;
    };

    // From end to end of the length that their middles span.
    struct Spread
    {
        Spread(double length, double radius)
            : span(std::max(0.0, length - 2.0 * radius))
            , count(1 + (int) std::ceil(span / widestSpacing(radius) - 0.01))
        {
        }

        // Neither a gap to walk through nor one to stand in.
        static double widestSpacing(double radius)
        {
            return std::max(2.0 * radius, 0.3);
        }

        double offsetOf(int index) const
        {
            return count == 1 ? 0.0 : span * ((double) index / (count - 1) - 0.5);
        }

        double span = 0.0;
        int count = 1;
    };

    void addBlock(const Furniture& furniture, const Block& block)
    {
        const auto across = World::localXAxis(furniture.yaw);
        const auto forward = World::localZAxis(furniture.yaw);
        const auto columns = Spread {block.width, block.radius};
        const auto rows = Spread {block.depth, block.radius};

        for (auto column = 0; column < columns.count; ++column)
            for (auto row = 0; row < rows.count; ++row)
            {
                const auto x = block.x + columns.offsetOf(column);
                const auto z = block.z + rows.offsetOf(row);

                posts.add({.position = {furniture.position.x + across.x * x
                                            + forward.x * z,
                                        furniture.position.z + across.z * x
                                            + forward.z * z},
                           .radius = block.radius});
            }
    }

    // Its glass back, its poster and its bench.
    void addBusShelter(const Furniture& furniture)
    {
        addBlock(furniture,
                 {.z = -0.555, .width = 3.83, .depth = 0.14, .radius = 0.07});
        addBlock(furniture,
                 {.x = 1.741, .width = 0.167, .depth = 1.137, .radius = 0.0835});
        addBlock(furniture,
                 {.x = -0.554,
                  .z = -0.198,
                  .width = 2.163,
                  .depth = 0.482,
                  .radius = 0.241});
    }

    eacp::Vector<Movement::Post> posts;
};
} // namespace

Movement::Posts solidPostsOf(const eacp::Vector<World::Tile>& tiles,
                             const eacp::Vector<Bridges::Bridge>& bridges,
                             const eacp::Vector<World::Ring>& streetWalls)
{
    auto collector = PostCollector {};

    for (const auto& tile: tiles)
    {
        for (const auto& furniture: tile.furniture)
            collector.add(furniture);

        for (const auto& amenity: tile.amenities)
            collector.add(amenity);
    }

    for (const auto& bridge: bridges)
        collector.add(bridge);

    for (const auto& ring: streetWalls)
        collector.addPier(ring);

    return collector.collected();
}
} // namespace blendiny::City
