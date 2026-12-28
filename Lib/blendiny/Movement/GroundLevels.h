#pragma once

#include <blendiny/World/Tile.h>

#include <array>
#include <cstdint>
#include <map>
#include <optional>

namespace blendiny::Movement
{
struct GroundLevel
{
    bool operator==(const GroundLevel&) const = default;

    int surface = 0;

    // Metres above the terrain.
    float level = 0.f;
};

// Keeps no reference to the tiles it is built from. Safe to query from several
// threads at once.
class GroundLevels
{
public:
    // Tiles sharing a key are combined, those of `districtGround`, such as SoHo's,
    // included. Throws std::out_of_range on an unknown surface code.
    explicit GroundLevels(const eacp::Vector<World::Tile>& tiles,
                          const eacp::Vector<World::Tile>& districtGround = {});

    // The highest ground at `point`, or nothing where there is none.
    std::optional<GroundLevel> levelAt(World::PointXZ point) const;

private:
    struct PointInCentimetres
    {
        double x = 0.0;
        double z = 0.0;
    };

    struct Corner
    {
        std::int32_t x = 0;
        std::int32_t z = 0;
    };

    struct Triangle
    {
        std::int64_t doubledArea() const;
        bool contains(PointInCentimetres point) const;

        std::array<Corner, 3> corners;
        GroundLevel ground;
    };

    struct CellRange
    {
        int firstColumn = 0;
        int lastColumn = 0;
        int firstRow = 0;
        int lastRow = 0;
    };

    class TileGround
    {
    public:
        void add(const World::GroundLayer& layer);

        // Call once, after the last add() and before the first levelAt().
        void buildIndex();

        std::optional<GroundLevel> levelAt(PointInCentimetres point) const;

    private:
        static constexpr auto cellsPerSide = 8;
        static constexpr auto numCells = cellsPerSide * cellsPerSide;

        static int cellCoordinate(double centimetres);
        static CellRange cellsTouching(const Triangle& triangle);

        // Highest level first, as are the triangles listed for each cell.
        eacp::Vector<Triangle> triangles;
        eacp::Vector<int> cellTriangles;

        // Cell n lists cellTriangles from cellStarts[n] to cellStarts[n + 1].
        std::array<int, numCells + 1> cellStarts {};
    };

    std::map<World::TileKey, TileGround> tileGrounds;
};
} // namespace blendiny::Movement
