#include "KerbStrips.h"

#include <blendiny/World/Surface.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <map>
#include <optional>
#include <utility>

namespace blendiny::Shapes
{
namespace
{
using World::PointXZ;

constexpr auto sidewalk = (int) World::Surface::Flags;
constexpr auto roadway = (int) World::Surface::Asphalt;

PointXZ operator+(PointXZ a, PointXZ b)
{
    return {a.x + b.x, a.z + b.z};
}

PointXZ operator-(PointXZ a, PointXZ b)
{
    return {a.x - b.x, a.z - b.z};
}

PointXZ operator*(PointXZ a, float scale)
{
    return {a.x * scale, a.z * scale};
}

// Positive when `b` turns towards -z from `a`, seen with x to the right.
float turnBetween(PointXZ a, PointXZ b)
{
    return a.z * b.x - a.x * b.z;
}

bool turnsUpwards(PointXZ a, PointXZ b, PointXZ c)
{
    return turnBetween(b - a, c - a) > 0.f;
}

bool runsAlongGridX(PointXZ along)
{
    constexpr auto cosine = 0.998027f;
    constexpr auto sine = 0.062791f;

    return std::abs(along.x * cosine - along.z * sine)
           > std::abs(along.x * sine + along.z * cosine);
}

// The asphalt of one tile, relative to its origin.
class AsphaltMap
{
public:
    explicit AsphaltMap(const World::Tile& tile)
    {
        cells.resize(cellsPerSide * cellsPerSide);

        for (auto& layer: tile.ground)
            if (layer.surface == roadway)
                add(layer);
    }

    bool contains(PointXZ point) const
    {
        auto holdsPoint = [&](int triangle)
        { return isInside(triangles[triangle], point); };

        return std::ranges::any_of(
            cells[cellIndexOf(point.z) * cellsPerSide + cellIndexOf(point.x)],
            holdsPoint);
    }

private:
    using Triangle = std::array<PointXZ, 3>;

    static constexpr auto cellsPerSide = 20;
    static constexpr auto cellSize =
        (float) World::TileKey::sizeInMetres / cellsPerSide;

    // The outer cells also hold what lies beyond the tile.
    static int cellIndexOf(float position)
    {
        auto index = (int) std::floor(position / cellSize);
        return std::clamp(index, 0, cellsPerSide - 1);
    }

    static bool isInside(const Triangle& corners, PointXZ point)
    {
        auto isBesideSide = [&](std::size_t side)
        {
            auto& from = corners[side];
            return turnBetween(corners[(side + 1) % 3] - from, point - from) >= 0.f;
        };

        return isBesideSide(0) && isBesideSide(1) && isBesideSide(2);
    }

    void add(const World::GroundLayer& layer)
    {
        for (auto first = 0; first + 2 < layer.triangleIndices.size(); first += 3)
        {
            auto cornerAt = [&](int corner)
            { return layer.points[(int) layer.triangleIndices[first + corner]]; };

            auto triangle = Triangle {cornerAt(0), cornerAt(1), cornerAt(2)};

            if (!turnsUpwards(triangle[0], triangle[1], triangle[2]))
                std::swap(triangle[1], triangle[2]);

            add(triangle);
        }
    }

    void add(const Triangle& triangle)
    {
        auto [left, right] =
            std::minmax({triangle[0].x, triangle[1].x, triangle[2].x});
        auto [top, bottom] =
            std::minmax({triangle[0].z, triangle[1].z, triangle[2].z});

        for (auto row = cellIndexOf(top); row <= cellIndexOf(bottom); ++row)
            for (auto column = cellIndexOf(left); column <= cellIndexOf(right);
                 ++column)
                cells[row * cellsPerSide + column].add(triangles.size());

        triangles.add(triangle);
    }

    eacp::Vector<Triangle> triangles;
    eacp::Vector<eacp::Vector<int>> cells;
};

class KerbStripBuilder
{
public:
    KerbStripBuilder(const GroundMesh& groundToUse,
                     const World::Tile& tile,
                     const World::Terrain& terrainToUse)
        : ground(groundToUse)
        , terrain(terrainToUse)
        , asphalt(tile)
        , origin(tile.key.origin())
    {
        for (auto& kerb: ground.kerbs)
            if (kerb.surface == sidewalk)
                addEdge(kerb);

        for (auto& edge: edges)
        {
            if (!hasAsphaltBeside(edge))
                continue;

            addStrip(edge, topStripOf(edge), -kerbTopWidth, sidewalk);
            addStrip(edge, KerbStrip::Gutter, gutterWidth, roadway);
        }
    }

    KerbStrips strips;

private:
    using PointKey = std::pair<std::uint32_t, std::uint32_t>;

    struct Edge
    {
        PointXZ from;
        PointXZ to;
        PointXZ outward;
    };

    struct Meeting
    {
        std::optional<PointXZ> outwardBefore;
        std::optional<PointXZ> outwardAfter;
    };

    struct Corner
    {
        std::uint32_t firstVertex = 0;
        PointXZ offset;
    };

    static PointKey keyOf(PointXZ point)
    {
        return {std::bit_cast<std::uint32_t>(point.x),
                std::bit_cast<std::uint32_t>(point.z)};
    }

    static KerbStrip topStripOf(const Edge& edge)
    {
        return runsAlongGridX(edge.to - edge.from) ? KerbStrip::TopAlongX
                                                   : KerbStrip::TopAlongZ;
    }

    PointXZ pointOf(std::uint32_t vertex) const
    {
        auto& found = ground.vertices[(int) vertex];
        return {found.x, found.z};
    }

    void addEdge(const KerbEdge& kerb)
    {
        auto from = pointOf(kerb.from);
        auto to = pointOf(kerb.to);
        auto along = to - from;
        auto length = std::hypot(along.x, along.z);

        if (length == 0.f)
            return;

        auto outward = PointXZ {along.z / length, -along.x / length};
        edges.add({from, to, outward});
        meetings[keyOf(from)].outwardAfter = outward;
        meetings[keyOf(to)].outwardBefore = outward;
    }

    // How far a strip one metre wide reaches out from an edge's end, so that it
    // meets the strip of the next edge.
    PointXZ reachAt(PointXZ point, const Edge& edge) const
    {
        constexpr auto sharpestJoinedCosine = -0.3f;
        auto& [before, after] = meetings.at(keyOf(point));

        if (!before || !after)
            return edge.outward;

        auto cosine = before->x * after->x + before->z * after->z;

        if (cosine < sharpestJoinedCosine)
            return edge.outward;

        return (*before + *after) * (1.f / (1.f + cosine));
    }

    bool hasAsphaltBeside(const Edge& edge) const
    {
        constexpr auto probeDistance = 0.2f;
        auto start = edge.from - origin + edge.outward * probeDistance;
        auto along = edge.to - edge.from;

        auto isAsphaltAt = [&](float share)
        { return asphalt.contains(start + along * share); };

        return isAsphaltAt(0.1f) && isAsphaltAt(0.5f) && isAsphaltAt(0.9f);
    }

    void addStrip(const Edge& edge, KerbStrip strip, float reach, int surface)
    {
        auto startOffset = reachAt(edge.from, edge) * reach;
        auto endOffset = reachAt(edge.to, edge) * reach;

        auto a = edge.from;
        auto b = edge.to;
        auto c = edge.to + endOffset;
        auto d = edge.from + startOffset;

        // The gutter lies on the other side of the kerb.
        auto isOutside = reach > 0.f;
        auto facesUp = [&](PointXZ first, PointXZ second, PointXZ third)
        {
            return isOutside ? turnsUpwards(first, second, third)
                             : turnsUpwards(first, third, second);
        };

        // Around the inside of a tight bend there is no room for a whole strip.
        if (!facesUp(a, b, c) || !facesUp(a, c, d))
            return;

        auto start = verticesAt(edge.from, startOffset, strip, surface);
        auto end = verticesAt(edge.to, endOffset, strip, surface);

        if (isOutside)
            strips.indices.add({start, end, end + 1, start, end + 1, start + 1});
        else
            strips.indices.add({start, end + 1, end, start, start + 1, end + 1});
    }

    // The vertex at the kerb; the one across the strip is next.
    std::uint32_t
        verticesAt(PointXZ point, PointXZ offset, KerbStrip strip, int surface)
    {
        auto [found, isNew] = corners.try_emplace({keyOf(point), strip});
        auto& corner = found->second;

        if (isNew || corner.offset != offset)
        {
            corner = {(std::uint32_t) strips.vertices.size(), offset};
            addVertex(point, strip, 0.f, surface);
            addVertex(point + offset, strip, widthOf(strip), surface);
        }

        return corner.firstVertex;
    }

    static float widthOf(KerbStrip strip)
    {
        return strip == KerbStrip::Gutter ? gutterWidth : kerbTopWidth;
    }

    void addVertex(PointXZ point, KerbStrip strip, float metresFromKerb, int surface)
    {
        auto step = terrain.spacing();
        auto heightAt = [&](float x, float z)
        { return terrain.heightAt({point.x + x, point.z + z}); };

        // The same slope as the ground mesh has.
        auto riseX = heightAt(step, 0.f) - heightAt(-step, 0.f);
        auto riseZ = heightAt(0.f, step) - heightAt(0.f, -step);
        auto run = 2.f * step;
        auto length = std::hypot(riseX, run, riseZ);

        strips.vertices.add({point.x,
                             heightAt(0.f, 0.f) + groundLevelOf(surface),
                             point.z,
                             -riseX / length,
                             run / length,
                             -riseZ / length,
                             strip,
                             metresFromKerb});
    }

    const GroundMesh& ground;
    const World::Terrain& terrain;
    AsphaltMap asphalt;
    PointXZ origin;
    eacp::Vector<Edge> edges;
    std::map<PointKey, Meeting> meetings;
    std::map<std::pair<PointKey, KerbStrip>, Corner> corners;
};
} // namespace

KerbStrips kerbStripsOf(const GroundMesh& ground,
                        const World::Tile& tile,
                        const World::Terrain& terrain)
{
    return std::move(KerbStripBuilder {ground, tile, terrain}.strips);
}
} // namespace blendiny::Shapes
