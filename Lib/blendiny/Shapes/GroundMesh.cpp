#include "GroundMesh.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <optional>
#include <unordered_map>
#include <utility>

namespace blendiny::Shapes
{
namespace
{
constexpr auto surfaceLevels = std::array {-0.145f,
                                           0.f,
                                           -0.19f,
                                           -0.173f,
                                           -0.158f,
                                           0.007f,
                                           -0.135f,
                                           0.012f,
                                           0.017f,
                                           0.019f,
                                           -0.107f,
                                           0.014f};

constexpr auto shoreSurface = 2;
constexpr auto seaWallBottom = -1.6f;

// Kerbs that turn by less than two degrees share their corner's vertices.
constexpr auto smallestSharedKerbCosine = 0.9994f;

constexpr auto largestHeightTolerance = 0.006f;
constexpr auto tileBorderHeightTolerance = 0.00025;
constexpr auto smallestDoubledArea = 1e-8;

// Two overlapping layers that each stray by a third of the gap between them
// keep the last third of it, so they never swap.
constexpr auto toleratedShareOfGap = 1.f / 3.f;

double heightToleranceOf(int surface)
{
    auto level = groundLevelOf(surface);
    auto tolerance = largestHeightTolerance;

    for (auto other: surfaceLevels)
        if (other != level)
            tolerance =
                std::min(tolerance, std::abs(other - level) * toleratedShareOfGap);

    return tolerance;
}

// In terrain cells from the grid's corner.
struct GridPoint
{
    double column = 0.0;
    double row = 0.0;
};

// Terrain is flat between three families of lines: whole columns, whole rows,
// and the diagonals where column + row is whole.
constexpr auto numLineFamilies = 3;

double positionAcross(GridPoint point, int lineFamily)
{
    if (lineFamily == 0)
        return point.column;

    if (lineFamily == 1)
        return point.row;

    return point.column + point.row;
}

GridPoint interpolate(GridPoint from, GridPoint to, double proportion)
{
    return {std::lerp(from.column, to.column, proportion),
            std::lerp(from.row, to.row, proportion)};
}

// World metres. Many triangles are thinner than the millimetre or two between
// neighbouring floats uptown, so they are only rounded once they are finished.
struct ExactPoint
{
    World::PointXZ rounded() const { return {(float) x, (float) z}; }

    double x = 0.0;
    double z = 0.0;
};

ExactPoint exactly(World::PointXZ point)
{
    return {point.x, point.z};
}

double distanceBetween(ExactPoint a, ExactPoint b)
{
    return std::hypot(b.x - a.x, b.z - a.z);
}

// Twice the area seen from above; positive when the triangle faces up.
double doubledAreaOf(ExactPoint a, ExactPoint b, ExactPoint c)
{
    return (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z);
}

bool facesUp(ExactPoint a, ExactPoint b, ExactPoint c)
{
    return doubledAreaOf(a, b, c) > smallestDoubledArea;
}

std::uint64_t keyOf(std::uint32_t first, std::uint32_t second)
{
    return (std::uint64_t) first << 32 | second;
}

// The same for points that round to the same vertex.
std::uint64_t keyOf(ExactPoint point)
{
    auto [x, z] = point.rounded();
    return keyOf(std::bit_cast<std::uint32_t>(x), std::bit_cast<std::uint32_t>(z));
}

struct GroundNormal
{
    float x = 0.f;
    float y = 1.f;
    float z = 0.f;
};

class TriangleSides
{
public:
    explicit TriangleSides(const eacp::Vector<std::uint32_t>& triangleIndices)
    {
        sides.reserve(triangleIndices.size());

        for (auto first = 0; first + 2 < triangleIndices.size(); first += 3)
        {
            auto a = triangleIndices[first];
            auto b = triangleIndices[first + 1];
            auto c = triangleIndices[first + 2];
            sides.add({keyOf(a, b), keyOf(b, c), keyOf(c, a)});
        }

        std::sort(sides.begin(), sides.end());
    }

    bool contains(std::uint32_t from, std::uint32_t to) const
    {
        return std::binary_search(sides.begin(), sides.end(), keyOf(from, to));
    }

private:
    eacp::Vector<std::uint64_t> sides;
};

struct GroundPoint
{
    ExactPoint position;
    double terrainHeight = 0.0;
};

// Where the terrain strays furthest from a straight side or a flat triangle.
struct WorstPoint
{
    GroundPoint point;
    double deviation = 0.0;
};

// Whoever splits a side must see its ends in the same order, or a kerb and the
// surface it belongs to would split it differently.
bool isInSplittingOrder(ExactPoint from, ExactPoint to)
{
    return from.x < to.x || (from.x == to.x && from.z <= to.z);
}

ExactPoint inWorld(const World::Tile& tile, World::PointXZ pointInTile)
{
    auto origin = exactly(tile.key.origin());
    return {origin.x + pointInTile.x, origin.z + pointInTile.z};
}

struct TileBounds
{
    ExactPoint lowest;
    ExactPoint highest;
};

TileBounds boundsOf(const World::Tile& tile)
{
    auto start = inWorld(tile, {});
    auto bounds = TileBounds {start, start};

    for (auto& layer: tile.ground)
    {
        for (auto& point: layer.points)
        {
            auto [x, z] = inWorld(tile, point);
            bounds.lowest = {std::min(bounds.lowest.x, x),
                             std::min(bounds.lowest.z, z)};
            bounds.highest = {std::max(bounds.highest.x, x),
                              std::max(bounds.highest.z, z)};
        }
    }

    return bounds;
}

// The terrain around one tile, in doubles: far uptown a float's rounding alone
// moves World::Terrain's heights by half a millimetre.
class TileTerrain
{
public:
    explicit TileTerrain(const World::Tile& tile, const World::Terrain& terrain)
        : corner(terrain.origin())
        , spacing(terrain.spacing())
        , tileStart(inWorld(tile, {}))
        , tileEnd(inWorld(tile, {tileSize, tileSize}))
    {
        auto bounds = boundsOf(tile);
        auto lowest = toGrid(bounds.lowest);
        auto highest = toGrid(bounds.highest);

        // Slopes look one sample past the cell a point is in.
        firstColumn = (int) std::floor(lowest.column) - 1;
        firstRow = (int) std::floor(lowest.row) - 1;
        numColumns = (int) std::floor(highest.column) + 3 - firstColumn;
        auto numRows = (int) std::floor(highest.row) + 3 - firstRow;

        for (auto row = 0; row < numRows; ++row)
            for (auto column = 0; column < numColumns; ++column)
            {
                auto sample = GridPoint {(double) firstColumn + column,
                                         (double) firstRow + row};
                samples.add(terrain.heightAt(toWorld(sample).rounded()));
            }

        auto isLevel = [&](double height) { return height == samples[0]; };
        flat = std::all_of(samples.begin(), samples.end(), isLevel);
    }

    bool isFlat() const { return flat; }

    GroundPoint at(ExactPoint position) const
    {
        return {position, heightAt(toGrid(position))};
    }

    WorstPoint worstAlong(GroundPoint from, GroundPoint to) const
    {
        if (flat)
            return {};

        if (!isInSplittingOrder(from.position, to.position))
            std::swap(from, to);

        auto worstDeviation = 0.0;
        auto worstHeight = 0.0;
        auto worstCrossing = GridPoint {};
        auto start = toGrid(from.position);
        auto end = toGrid(to.position);

        for (auto lineFamily = 0; lineFamily < numLineFamilies; ++lineFamily)
        {
            auto first = positionAcross(start, lineFamily);
            auto last = positionAcross(end, lineFamily);
            auto [lowest, highest] = std::minmax(first, last);

            for (auto line = std::floor(lowest) + 1.0; line < highest; line += 1.0)
            {
                auto proportion = (line - first) / (last - first);
                auto crossing = interpolate(start, end, proportion);
                auto straight =
                    std::lerp(from.terrainHeight, to.terrainHeight, proportion);
                auto height = heightAt(crossing);
                auto deviation = std::abs(height - straight);

                if (deviation > worstDeviation)
                {
                    worstDeviation = deviation;
                    worstHeight = height;
                    worstCrossing = crossing;
                }
            }
        }

        return {{toWorld(worstCrossing), worstHeight}, worstDeviation};
    }

    // Among the terrain's own samples.
    WorstPoint worstInside(GroundPoint a, GroundPoint b, GroundPoint c) const
    {
        auto worst = WorstPoint {};
        auto gridA = toGrid(a.position);
        auto gridB = toGrid(b.position);
        auto gridC = toGrid(c.position);

        auto [left, right] = std::minmax({gridA.column, gridB.column, gridC.column});
        auto [top, bottom] = std::minmax({gridA.row, gridB.row, gridC.row});
        auto area = doubledAreaOf(a.position, b.position, c.position);

        for (auto row = std::ceil(top); row <= bottom; row += 1.0)
        {
            for (auto column = std::ceil(left); column <= right; column += 1.0)
            {
                auto position = toWorld({column, row});
                auto shareOfA =
                    doubledAreaOf(position, b.position, c.position) / area;
                auto shareOfB =
                    doubledAreaOf(a.position, position, c.position) / area;
                auto shareOfC = 1.0 - shareOfA - shareOfB;

                constexpr auto rounding = -1e-12;

                if (shareOfA < rounding || shareOfB < rounding
                    || shareOfC < rounding)
                    continue;

                auto sampled =
                    GroundPoint {position, sampleAt((int) column, (int) row)};
                auto level = shareOfA * a.terrainHeight + shareOfB * b.terrainHeight
                             + shareOfC * c.terrainHeight;
                auto deviation = std::abs(sampled.terrainHeight - level);

                if (deviation > worst.deviation)
                    worst = {sampled, deviation};
            }
        }

        return worst;
    }

    // Where a surface's outline must be split for a straight line to follow the
    // terrain. The neighbouring tile splits its own copy of a tile border, so
    // both follow the terrain closely enough there to meet.
    std::optional<GroundPoint>
        outlineSplit(GroundPoint from, GroundPoint to, double tolerance) const
    {
        auto worst = worstAlong(from, to);
        auto isOnBorder = isOnTileBorder(from.position, to.position);

        if (worst.deviation <= (isOnBorder ? tileBorderHeightTolerance : tolerance))
            return {};

        return worst.point;
    }

    // Smooth, and the same from every tile that touches this point.
    GroundNormal normalAt(ExactPoint position) const
    {
        if (flat)
            return {};

        auto riseAlongX = [&](int column, int row)
        { return sampleAt(column + 1, row) - sampleAt(column - 1, row); };

        auto riseAlongZ = [&](int column, int row)
        { return sampleAt(column, row + 1) - sampleAt(column, row - 1); };

        auto point = toGrid(position);
        auto riseX = acrossCell(point, riseAlongX);
        auto riseZ = acrossCell(point, riseAlongZ);
        auto run = 2.0 * spacing;
        auto length = std::hypot(riseX, run, riseZ);

        return {(float) (-riseX / length),
                (float) (run / length),
                (float) (-riseZ / length)};
    }

private:
    // Linear across each cell's two triangles, like World::Terrain.
    template <typename ValueAt>
    static double acrossCell(GridPoint point, const ValueAt& valueAt)
    {
        auto column = (int) std::floor(point.column);
        auto row = (int) std::floor(point.row);
        auto s = point.column - column;
        auto t = point.row - row;

        auto alongX = valueAt(column + 1, row);
        auto alongZ = valueAt(column, row + 1);

        if (s + t <= 1.0)
            return valueAt(column, row) * (1.0 - s - t) + alongX * s + alongZ * t;

        return valueAt(column + 1, row + 1) * (s + t - 1.0) + alongZ * (1.0 - s)
               + alongX * (1.0 - t);
    }

    double heightAt(GridPoint point) const
    {
        return acrossCell(
            point, [&](int column, int row) { return sampleAt(column, row); });
    }

    double sampleAt(int column, int row) const
    {
        return samples[(row - firstRow) * numColumns + column - firstColumn];
    }

    bool isOnTileBorder(ExactPoint from, ExactPoint to) const
    {
        return (from.x == to.x && (from.x == tileStart.x || from.x == tileEnd.x))
               || (from.z == to.z && (from.z == tileStart.z || from.z == tileEnd.z));
    }

    GridPoint toGrid(ExactPoint point) const
    {
        return {(point.x - corner.x) * cellsPerMetre,
                (point.z - corner.z) * cellsPerMetre};
    }

    ExactPoint toWorld(GridPoint point) const
    {
        return {corner.x + point.column * spacing, corner.z + point.row * spacing};
    }

    static constexpr auto tileSize = (float) World::TileKey::sizeInMetres;

    World::PointXZ corner;
    double spacing = 1.0;
    double cellsPerMetre = 1.0 / spacing;
    ExactPoint tileStart;
    ExactPoint tileEnd;
    int firstColumn = 0;
    int firstRow = 0;
    int numColumns = 0;
    eacp::Vector<double> samples;
    bool flat = false;
};

// Triangles waiting for a check, each at most once.
class WaitingTriangles
{
public:
    void add(int triangle)
    {
        if (triangle >= isWaiting.size())
            isWaiting.resize(triangle + 1);

        if (!std::exchange(isWaiting[triangle], true))
            waiting.add(triangle);
    }

    int take()
    {
        auto triangle = waiting.back();
        waiting.pop_back();
        isWaiting[triangle] = false;
        return triangle;
    }

    bool empty() const { return waiting.empty(); }

private:
    eacp::Vector<int> waiting;
    eacp::Vector<char> isWaiting;
};

// One layer's triangles, reshaped until they follow the terrain. The layer's
// outline keeps its shape: points are added along it, never moved.
class SurfaceMesh
{
public:
    using Corners = std::array<int, 3>;

    SurfaceMesh(const TileTerrain& terrainToUse,
                double toleranceToUse,
                const eacp::Vector<GroundPoint>& layerPoints,
                const eacp::Vector<std::uint32_t>& triangleIndices)
        : terrain(terrainToUse)
        , tolerance(toleranceToUse)
    {
        addTriangles(layerPoints, triangleIndices);

        if (terrain.isFlat())
            return;

        findNeighbours();
        splitOutline();
        followTerrain();
    }

    int numTriangles() const { return triangles.size(); }

    const GroundPoint& cornerOf(int triangle, int corner) const
    {
        return points[triangles[triangle].corners[(std::size_t) corner % 3]];
    }

    int pointIndexOf(int triangle, int corner) const
    {
        return triangles[triangle].corners[(std::size_t) corner];
    }

    int numPoints() const { return points.size(); }

private:
    static constexpr auto noNeighbour = -1;

    // Side n runs from corner n to the next one.
    struct Triangle
    {
        Corners corners {};
        Corners neighbours {noNeighbour, noNeighbour, noNeighbour};
    };

    // A side seen from its triangle: from a to b, with c opposite.
    struct Side
    {
        int a = 0;
        int b = 0;
        int c = 0;
        int across = noNeighbour;
        int acrossBC = noNeighbour;
        int acrossCA = noNeighbour;
    };

    void addTriangles(const eacp::Vector<GroundPoint>& layerPoints,
                      const eacp::Vector<std::uint32_t>& triangleIndices)
    {
        auto pointAt = std::unordered_map<std::uint64_t, int> {};
        auto pointOf = eacp::Vector<int> {};
        pointAt.reserve((std::size_t) layerPoints.size());

        for (auto& point: layerPoints)
        {
            auto [found, isNew] =
                pointAt.try_emplace(keyOf(point.position), points.size());

            if (isNew)
                points.add(point);

            pointOf.add(found->second);
        }

        for (auto first = 0; first + 2 < triangleIndices.size(); first += 3)
        {
            auto a = pointOf[(int) triangleIndices[first]];
            auto b = pointOf[(int) triangleIndices[first + 1]];
            auto c = pointOf[(int) triangleIndices[first + 2]];

            if (isUsable(a, b, c))
                triangles.add({.corners = {a, b, c}});
        }
    }

    void findNeighbours()
    {
        struct FoundSide
        {
            std::uint64_t key = 0;
            int triangle = 0;
            int side = 0;
        };

        auto found = eacp::Vector<FoundSide> {};
        found.reserve(triangles.size() * 3);

        for (auto triangle = 0; triangle < triangles.size(); ++triangle)
        {
            for (auto side = 0; side < 3; ++side)
            {
                auto from = pointIndexOf(triangle, side);
                auto to = pointIndexOf(triangle, (side + 1) % 3);
                auto [low, high] = std::minmax(from, to);
                found.add({keyOf((std::uint32_t) low, (std::uint32_t) high),
                           triangle,
                           side});
            }
        }

        std::sort(found.begin(),
                  found.end(),
                  [](auto& a, auto& b) { return a.key < b.key; });

        for (auto first = 0; first < found.size();)
        {
            auto end = first + 1;

            while (end < found.size() && found[end].key == found[first].key)
                ++end;

            if (end - first == 2)
                join(found[first].triangle,
                     found[first].side,
                     found[first + 1].triangle,
                     found[first + 1].side);

            first = end;
        }
    }

    void join(int first, int firstSide, int second, int secondSide)
    {
        if (pointIndexOf(first, firstSide) == pointIndexOf(second, secondSide))
            return;

        triangles[first].neighbours[(std::size_t) firstSide] = second;
        triangles[second].neighbours[(std::size_t) secondSide] = first;
    }

    void splitOutline()
    {
        for (auto triangle = 0; triangle < triangles.size(); ++triangle)
            for (auto side = 0; side < 3; ++side)
                while (splitOutlineSide(triangle, side))
                {
                }
    }

    bool splitOutlineSide(int triangle, int side)
    {
        auto [a, b, c, across, acrossBC, acrossCA] = sideOf(triangle, side);

        if (across != noNeighbour)
            return false;

        auto split = terrain.outlineSplit(points[a], points[b], tolerance);
        return split && splitSide(triangle, side, *split);
    }

    void followTerrain()
    {
        for (auto triangle = 0; triangle < triangles.size(); ++triangle)
            checkLater(triangle);

        // Most sides follow the terrain once its samples are in place.
        while (true)
        {
            if (!unshaped.empty())
                improveShape(unshaped.take());
            else if (!unsampled.empty())
                addWorstSample(unsampled.take());
            else if (!unfitted.empty())
                splitInnerSides(unfitted.take());
            else
                return;
        }
    }

    void checkLater(int triangle)
    {
        unshaped.add(triangle);
        unsampled.add(triangle);
        unfitted.add(triangle);
    }

    void improveShape(int triangle)
    {
        for (auto side = 0; side < 3; ++side)
        {
            if (shouldTurn(triangle, side))
            {
                turnSide(triangle, side);
                return;
            }
        }
    }

    void addWorstSample(int triangle)
    {
        auto [sample, deviation] = terrain.worstInside(
            cornerOf(triangle, 0), cornerOf(triangle, 1), cornerOf(triangle, 2));

        if (deviation > tolerance)
            splitInside(triangle, sample);
    }

    void splitInnerSides(int triangle)
    {
        for (auto side = 0; side < 3; ++side)
            if (splitInnerSide(triangle, side))
                return;
    }

    bool splitInnerSide(int triangle, int side)
    {
        auto [a, b, c, across, acrossBC, acrossCA] = sideOf(triangle, side);

        if (across == noNeighbour)
            return false;

        auto [point, deviation] = terrain.worstAlong(points[a], points[b]);
        return deviation > tolerance && splitSide(triangle, side, point);
    }

    // Delaunay's rule: whether the other diagonal of the two triangles that meet
    // here makes them fatter.
    bool shouldTurn(int triangle, int side) const
    {
        auto [a, b, c, across, acrossBC, acrossCA] = sideOf(triangle, side);

        if (across == noNeighbour)
            return false;

        auto d = sideOf(across, sideFrom(across, b)).c;

        return areOppositeAnglesWide(a, b, c, d) && isUsable(a, d, c)
               && isUsable(d, b, c);
    }

    bool areOppositeAnglesWide(int a, int b, int c, int d) const
    {
        auto cosineAt = [&](int tip)
        {
            auto from = points[tip].position;
            auto toA = points[a].position;
            auto toB = points[b].position;
            return (toA.x - from.x) * (toB.x - from.x)
                   + (toA.z - from.z) * (toB.z - from.z);
        };

        auto sineC = doubledAreaOf(a, b, c);
        auto sineD = doubledAreaOf(b, a, d);
        auto cosineC = cosineAt(c);
        auto cosineD = cosineAt(d);
        auto scale = (sineC + std::abs(cosineC)) * (sineD + std::abs(cosineD));

        // The angles add up to more than a half turn.
        constexpr auto rounding = 1e-9;
        return sineC * cosineD + cosineC * sineD < -rounding * scale;
    }

    void turnSide(int triangle, int side)
    {
        auto [a, b, c, across, acrossBC, acrossCA] = sideOf(triangle, side);
        auto other = sideOf(across, sideFrom(across, b));
        auto d = other.c;

        triangles[triangle] = {{a, d, c}, {other.acrossBC, across, acrossCA}};
        triangles[across] = {{d, b, c}, {other.acrossCA, acrossBC, triangle}};

        for (auto changed: {triangle, across})
            tellNeighbours(changed);
    }

    // A point on a side is left for splitInnerSides.
    void splitInside(int triangle, const GroundPoint& point)
    {
        auto [a, b, c, across, acrossBC, acrossCA] = sideOf(triangle, 0);

        if (!isUsable(a, b, point) || !isUsable(b, c, point)
            || !isUsable(c, a, point))
            return;

        auto p = addPoint(point);
        auto second = triangles.size();
        auto third = second + 1;

        triangles[triangle] = {{a, b, p}, {across, second, third}};
        triangles.add(Triangle {{b, c, p}, {acrossBC, third, triangle}});
        triangles.add(Triangle {{c, a, p}, {acrossCA, triangle, second}});

        for (auto changed: {triangle, second, third})
            tellNeighbours(changed);
    }

    bool splitSide(int triangle, int side, const GroundPoint& point)
    {
        auto [a, b, c, across, acrossBC, acrossCA] = sideOf(triangle, side);

        if (!isUsable(c, a, point) || !isUsable(b, c, point))
            return false;

        auto isInner = across != noNeighbour;
        auto other = isInner ? sideOf(across, sideFrom(across, b)) : Side {};
        auto d = other.c;

        if (isInner && (!isUsable(d, b, point) || !isUsable(a, d, point)))
            return false;

        auto p = addPoint(point);
        auto half = triangles.size();
        auto otherHalf = isInner ? half + 1 : noNeighbour;

        // Corner `side` stays where it was, for splitOutline to go on from.
        auto first = Triangle {};
        setSide(first, side, a, otherHalf);
        setSide(first, side + 1, p, half);
        setSide(first, side + 2, c, acrossCA);
        triangles[triangle] = first;
        triangles.add(Triangle {{p, b, c}, {across, acrossBC, triangle}});

        if (isInner)
        {
            triangles[across] = {{b, p, d}, {half, otherHalf, other.acrossCA}};
            triangles.add(Triangle {{p, a, d}, {triangle, other.acrossBC, across}});
            tellNeighbours(across);
            tellNeighbours(otherHalf);
        }

        tellNeighbours(triangle);
        tellNeighbours(half);
        return true;
    }

    static void setSide(Triangle& triangle, int side, int from, int across)
    {
        auto index = (std::size_t) side % 3;
        triangle.corners[index] = from;
        triangle.neighbours[index] = across;
    }

    void tellNeighbours(int triangle)
    {
        for (auto side = 0; side < 3; ++side)
        {
            auto found = sideOf(triangle, side);

            if (found.across != noNeighbour)
                triangles[found.across]
                    .neighbours[(std::size_t) sideFrom(found.across, found.b)] =
                    triangle;
        }

        checkLater(triangle);
    }

    int sideFrom(int triangle, int point) const
    {
        auto& corners = triangles[triangle].corners;

        if (corners[0] == point)
            return 0;

        return corners[1] == point ? 1 : 2;
    }

    Side sideOf(int triangle, int side) const
    {
        auto& [corners, neighbours] = triangles[triangle];
        auto first = (std::size_t) side % 3;
        auto second = (first + 1) % 3;
        auto third = (first + 2) % 3;

        return {corners[first],
                corners[second],
                corners[third],
                neighbours[first],
                neighbours[second],
                neighbours[third]};
    }

    int addPoint(const GroundPoint& point)
    {
        points.add(point);
        return points.size() - 1;
    }

    double doubledAreaOf(int a, int b, int c) const
    {
        return Shapes::doubledAreaOf(
            points[a].position, points[b].position, points[c].position);
    }

    bool isUsable(int a, int b, int c) const { return isUsable(a, b, points[c]); }

    bool isUsable(int a, int b, const GroundPoint& c) const
    {
        return facesUp(points[a].position, points[b].position, c.position);
    }

    const TileTerrain& terrain;
    double tolerance = 0.0;
    eacp::Vector<GroundPoint> points;
    eacp::Vector<Triangle> triangles;
    WaitingTriangles unshaped;
    WaitingTriangles unsampled;
    WaitingTriangles unfitted;
};

class GroundDraper
{
public:
    GroundDraper(const World::Tile& tile, const World::Terrain& terrainToUse)
        : terrain(tile, terrainToUse)
    {
        for (auto& layer: tile.ground)
        {
            auto points = eacp::Vector<GroundPoint> {};
            points.reserve(layer.points.size());

            for (auto& point: layer.points)
                points.add(terrain.at(inWorld(tile, point)));

            addLayer(layer, points);
        }
    }

    GroundMesh mesh;

private:
    void addLayer(const World::GroundLayer& layer,
                  const eacp::Vector<GroundPoint>& points)
    {
        surface = layer.surface;
        isCobbled = layer.isCobbled;
        isSohoStone = layer.isSohoStone;
        level = groundLevelOf(surface);
        heightTolerance = heightToleranceOf(surface);

        addTop({terrain, heightTolerance, points, layer.triangleIndices});
        addKerbs(layer, points);
    }

    void addTop(const SurfaceMesh& top)
    {
        constexpr auto notAdded = -1;
        auto vertexOf = eacp::Vector<int> {};
        vertexOf.resize(top.numPoints(), notAdded);

        auto roundedCorner = [&](int triangle, int corner)
        { return exactly(top.cornerOf(triangle, corner).position.rounded()); };

        for (auto triangle = 0; triangle < top.numTriangles(); ++triangle)
        {
            // Rounding closes the thinnest triangles between their neighbours.
            if (!facesUp(roundedCorner(triangle, 0),
                         roundedCorner(triangle, 1),
                         roundedCorner(triangle, 2)))
                continue;

            for (auto corner = 0; corner < 3; ++corner)
            {
                auto& vertex = vertexOf[top.pointIndexOf(triangle, corner)];

                if (vertex == notAdded)
                {
                    vertex = mesh.vertices.size();
                    addTopVertex(top.cornerOf(triangle, corner));
                }

                mesh.indices.add((std::uint32_t) vertex);
            }
        }
    }

    void addTopVertex(const GroundPoint& point)
    {
        addVertex(point.position,
                  heightOfSurface(point),
                  terrain.normalAt(point.position),
                  surface);
    }

    void addKerbs(const World::GroundLayer& layer,
                  const eacp::Vector<GroundPoint>& points)
    {
        kerbPosts.clear();

        if (layer.skirtIndices.empty())
            return;

        auto sides = TriangleSides {layer.triangleIndices};

        for (auto first = 0; first + 1 < layer.skirtIndices.size(); first += 2)
        {
            auto from = layer.skirtIndices[first];
            auto to = layer.skirtIndices[first + 1];

            // A kerb runs against its own triangle's winding, but about one in
            // 400 is stored the other way round.
            if (sides.contains(from, to) && !sides.contains(to, from))
                std::swap(from, to);

            addKerb(points[(int) from], points[(int) to]);
        }
    }

    void addKerb(const GroundPoint& start, const GroundPoint& end)
    {
        auto length = distanceBetween(start.position, end.position);

        if (length == 0.0)
            return;

        auto alongX = end.position.x - start.position.x;
        auto alongZ = end.position.z - start.position.z;
        auto outward = GroundNormal {
            (float) (alongZ / length), 0.f, (float) (-alongX / length)};

        addKerbFaces(start, end, outward);
    }

    void addKerbFaces(const GroundPoint& start,
                      const GroundPoint& end,
                      GroundNormal outward)
    {
        if (auto split = terrain.outlineSplit(start, end, heightTolerance))
        {
            addKerbFaces(start, *split, outward);
            addKerbFaces(*split, end, outward);
            return;
        }

        auto from = kerbPostAt(start, outward);
        auto to = kerbPostAt(end, outward);

        if (from == to)
            return;

        mesh.indices.add({from, to, from + 1, to, to + 1, from + 1});
        mesh.kerbs.add({from, to, surface, isSohoStone});
    }

    // The post's top vertex; its bottom one is next.
    std::uint32_t kerbPostAt(const GroundPoint& point, GroundNormal outward)
    {
        auto [found, isNew] =
            kerbPosts.try_emplace(keyOf(point.position), mesh.vertices.size());

        if (!isNew)
        {
            auto& shared = mesh.vertices[found->second];
            auto cosine = shared.normalX * outward.x + shared.normalZ * outward.z;

            if (cosine >= smallestSharedKerbCosine)
                return (std::uint32_t) found->second;

            found->second = mesh.vertices.size();
        }

        auto top = heightOfSurface(point);
        addVertex(point.position, top, outward, kerbSurface);
        addVertex(point.position, kerbBottom(top), outward, kerbSurface);
        return (std::uint32_t) found->second;
    }

    float heightOfSurface(const GroundPoint& point) const
    {
        return (float) (point.terrainHeight + level);
    }

    float kerbBottom(float top) const
    {
        auto bottom = top - kerbDrop;
        return surface == shoreSurface ? std::min(bottom, seaWallBottom) : bottom;
    }

    void addVertex(ExactPoint point,
                   float height,
                   GroundNormal normal,
                   int vertexSurface)
    {
        auto [x, z] = point.rounded();
        auto isTop = vertexSurface != kerbSurface;
        mesh.vertices.add({x,
                           height,
                           z,
                           normal.x,
                           normal.y,
                           normal.z,
                           vertexSurface,
                           isCobbled && isTop,
                           isSohoStone && isTop});
    }

    TileTerrain terrain;
    std::unordered_map<std::uint64_t, int> kerbPosts;
    int surface = 0;
    bool isCobbled = false;
    bool isSohoStone = false;
    float level = 0.f;
    double heightTolerance = 0.0;
};
} // namespace

float groundLevelOf(int surface)
{
    return surfaceLevels.at((std::size_t) surface);
}

GroundMesh groundMeshOf(const World::Tile& tile, const World::Terrain& terrain)
{
    return std::move(GroundDraper {tile, terrain}.mesh);
}
} // namespace blendiny::Shapes
