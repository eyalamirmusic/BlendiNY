#include "TunnelRoads.h"

#include "Rings.h"

#include <blendiny/World/Surface.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numeric>
#include <set>
#include <utility>

namespace blendiny::Shapes
{
namespace
{
using World::GroundLayer;
using World::PointXZ;
using World::Ring;
using World::RoadClass;

// Between a tunnel's centreline and the nearest corner of the asphalt above it.
constexpr auto tunnelReach = 10.0;

struct Centreline
{
    PointXZ from;
    PointXZ to;
};

using Centrelines = eacp::Vector<Centreline>;
using Streets = eacp::Vector<World::StreetSegment>;
using WholeCentimetres = std::pair<int, int>;

WholeCentimetres centimetresOf(PointXZ point)
{
    return {(int) std::lround(point.x * 100.f), (int) std::lround(point.z * 100.f)};
}

// Positive on one side of the line, and negative on the other.
double sideOfLine(const Centreline& line, PointXZ point)
{
    auto alongX = (double) line.to.x - line.from.x;
    auto alongZ = (double) line.to.z - line.from.z;
    return alongX * ((double) point.z - line.from.z)
           - alongZ * ((double) point.x - line.from.x);
}

// In whole centimetres, as the archive's points are.
PointXZ pointBetween(PointXZ from, PointXZ to, double share)
{
    auto between = [&](double a, double b)
    { return (float) std::round(std::lerp(a, b, share) * 100.0) / 100.f; };

    return {between(from.x, to.x), between(from.z, to.z)};
}

double distanceTo(const Centreline& line, PointXZ point)
{
    auto alongX = (double) line.to.x - line.from.x;
    auto alongZ = (double) line.to.z - line.from.z;
    auto offsetX = (double) point.x - line.from.x;
    auto offsetZ = (double) point.z - line.from.z;
    auto squaredLength = alongX * alongX + alongZ * alongZ;
    auto share = squaredLength > 0.0
                     ? (offsetX * alongX + offsetZ * alongZ) / squaredLength
                     : 0.0;
    share = std::clamp(share, 0.0, 1.0);

    return std::hypot(offsetX - alongX * share, offsetZ - alongZ * share);
}

double distanceToNearest(const Centrelines& lines, PointXZ point)
{
    auto nearest = HUGE_VAL;

    for (auto& line: lines)
        nearest = std::min(nearest, distanceTo(line, point));

    return nearest;
}

PointXZ middleOfRing(const Ring& corners)
{
    auto x = 0.0;
    auto z = 0.0;

    for (auto corner: corners)
    {
        x += corner.x;
        z += corner.z;
    }

    return {(float) (x / corners.size()), (float) (z / corners.size())};
}

bool areOnBothSides(const Centreline& line, const Ring& points)
{
    auto isLeft = [&](PointXZ point) { return sideOfLine(line, point) > 0.0; };
    auto isRight = [&](PointXZ point) { return sideOfLine(line, point) < 0.0; };

    return std::ranges::any_of(points, isLeft)
           && std::ranges::any_of(points, isRight);
}

// For a convex ring or a line's two ends.
bool isCutBy(const Ring& corners, const Centreline& cut)
{
    if (!areOnBothSides(cut, corners))
        return false;

    for (auto index = 0; index < corners.size(); ++index)
    {
        auto edge =
            Centreline {corners[index], corners[(index + 1) % corners.size()]};
        auto within = sideOfLine(edge, middleOfRing(corners));

        if (sideOfLine(edge, cut.from) * within < 0.0
            && sideOfLine(edge, cut.to) * within < 0.0)
            return false;
    }

    return true;
}

std::array<Ring, 2> halvesOf(const Ring& corners, const Centreline& cut)
{
    auto halves = std::array<Ring, 2> {};

    for (auto index = 0; index < corners.size(); ++index)
    {
        auto from = corners[index];
        auto to = corners[(index + 1) % corners.size()];
        auto fromSide = sideOfLine(cut, from);
        auto toSide = sideOfLine(cut, to);

        if (fromSide >= 0.0)
            halves[0].add(from);

        if (fromSide <= 0.0)
            halves[1].add(from);

        if (fromSide * toSide < 0.0)
        {
            auto crossing = pointBetween(from, to, fromSide / (fromSide - toSide));
            halves[0].add(crossing);
            halves[1].add(crossing);
        }
    }

    return halves;
}

// Everything is relative to the tile's origin, as its ground is.
class TunnelCut
{
public:
    TunnelCut(PointXZ tileOrigin,
              const eacp::Vector<Ring>& shorelineToUse,
              const Streets& cityTunnels,
              const Streets& cityBridges)
        : origin(tileOrigin)
        , shoreline(shorelineToUse)
        , tunnels(centrelinesNear(cityTunnels))
    {
        if (tunnels.empty())
            return;

        bridges = centrelinesNear(cityBridges);
        findCoastInTile();
    }

    bool hasTunnel() const { return !tunnels.empty(); }

    void removeFrom(GroundLayer& layer) const
    {
        auto triangles = eacp::Vector<eacp::Vector<Piece>> {};

        for (auto first = 0; first < layer.triangleIndices.size(); first += 3)
            triangles.add(piecesOf({cornerOf(layer, first),
                                    cornerOf(layer, first + 1),
                                    cornerOf(layer, first + 2)}));

        auto removed = cornersAboveTunnels(triangles);

        if (removed.empty())
            return;

        auto isRemoved = [&](const Piece& piece)
        {
            return piece.isOverWater
                   && removed.contains(centimetresOf(piece.corners[0]));
        };

        auto kept = eacp::Vector<std::uint32_t> {};

        for (auto index = 0; index < triangles.size(); ++index)
        {
            auto& pieces = triangles[index];

            if (std::ranges::none_of(pieces, isRemoved))
            {
                for (auto corner = 0; corner < 3; ++corner)
                    kept.add(layer.triangleIndices[index * 3 + corner]);

                continue;
            }

            for (auto& piece: pieces)
                if (!isRemoved(piece))
                    addFan(layer.points, kept, piece.corners);
        }

        layer.triangleIndices = std::move(kept);
        removeSkirts(layer, removed);
    }

private:
    // Convex, and wound like the triangle it is a part of.
    struct Piece
    {
        Ring corners;
        bool isOverWater = false;
    };

    using Corners = std::set<WholeCentimetres>;

    PointXZ inTile(PointXZ point) const
    {
        return {point.x - origin.x, point.z - origin.z};
    }

    static PointXZ cornerOf(const GroundLayer& layer, int index)
    {
        return layer.points[(int) layer.triangleIndices[index]];
    }

    static bool mayTouchTile(const Centreline& line, float margin)
    {
        constexpr auto side = (float) World::TileKey::sizeInMetres;
        auto isBeside = [&](float a, float b)
        { return std::max(a, b) < -margin || std::min(a, b) > side + margin; };

        return !isBeside(line.from.x, line.to.x)
               && !isBeside(line.from.z, line.to.z);
    }

    Centrelines centrelinesNear(const Streets& streets) const
    {
        auto lines = Centrelines {};

        for (auto& street: streets)
        {
            auto line = Centreline {inTile(street.start), inTile(street.end)};

            if (mayTouchTile(line, (float) tunnelReach))
                lines.add(line);
        }

        return lines;
    }

    void findCoastInTile()
    {
        for (auto& ring: shoreline)
            for (auto index = 0; index < ring.size(); ++index)
            {
                auto edge = Centreline {inTile(ring[index]),
                                        inTile(ring[(index + 1) % ring.size()])};

                if (mayTouchTile(edge, 0.f))
                    coast.add(edge);
            }
    }

    bool isOverWater(PointXZ point) const
    {
        auto inWorld = PointXZ {point.x + origin.x, point.z + origin.z};
        return std::ranges::none_of(
            shoreline, [&](const Ring& ring) { return isInside(ring, inWorld); });
    }

    // Each is all on land or all over water.
    eacp::Vector<Piece> piecesOf(const Ring& corners) const
    {
        auto rings = eacp::Vector<Ring> {corners};

        for (auto& cut: coast)
        {
            if (!isCutBy(corners, cut))
                continue;

            auto parts = eacp::Vector<Ring> {};

            for (auto& ring: rings)
                for (auto& half: halvesOf(ring, cut))
                    if (half.size() >= corners.size())
                        parts.add(half);

            rings = std::move(parts);
        }

        auto pieces = eacp::Vector<Piece> {};

        for (auto& ring: rings)
            pieces.add({ring, isOverWater(middleOfRing(ring))});

        return pieces;
    }

    Corners
        cornersAboveTunnels(const eacp::Vector<eacp::Vector<Piece>>& triangles) const
    {
        auto numbers = std::map<WholeCentimetres, int> {};
        auto parents = eacp::Vector<int> {};

        auto rootOf = [&](int number)
        {
            while (parents[number] != number)
                number = parents[number];

            return number;
        };

        auto numberOf = [&](PointXZ corner)
        {
            auto [found, isNew] =
                numbers.try_emplace(centimetresOf(corner), parents.size());

            if (isNew)
                parents.add(found->second);

            return found->second;
        };

        for (auto& pieces: triangles)
            for (auto& piece: pieces)
            {
                if (!piece.isOverWater)
                    continue;

                for (auto corner: piece.corners)
                {
                    auto root = rootOf(numberOf(corner));
                    parents[root] = rootOf(numberOf(piece.corners[0]));
                }
            }

        auto toTunnel = eacp::Vector<double> {};
        auto toBridge = eacp::Vector<double> {};
        toTunnel.resize(parents.size(), HUGE_VAL);
        toBridge.resize(parents.size(), HUGE_VAL);

        for (auto& [corner, number]: numbers)
        {
            auto point = PointXZ {(float) corner.first / 100.f,
                                  (float) corner.second / 100.f};
            auto root = rootOf(number);
            toTunnel[root] =
                std::min(toTunnel[root], distanceToNearest(tunnels, point));
            toBridge[root] =
                std::min(toBridge[root], distanceToNearest(bridges, point));
        }

        auto result = Corners {};

        for (auto& [corner, number]: numbers)
        {
            auto root = rootOf(number);

            if (toTunnel[root] <= tunnelReach && toTunnel[root] < toBridge[root])
                result.insert(corner);
        }

        return result;
    }

    static void addFan(eacp::Vector<PointXZ>& points,
                       eacp::Vector<std::uint32_t>& indices,
                       const Ring& corners)
    {
        auto first = (std::uint32_t) points.size();
        auto numCorners = (std::uint32_t) corners.size();
        points.addFrom(corners);

        for (auto corner = 2u; corner < numCorners; ++corner)
            indices.add({first, first + corner - 1, first + corner});
    }

    void removeSkirts(GroundLayer& layer, const Corners& removed) const
    {
        auto isRemoved = [&](const Piece& piece)
        {
            return piece.isOverWater
                   && std::ranges::any_of(
                       piece.corners,
                       [&](PointXZ corner)
                       { return removed.contains(centimetresOf(corner)); });
        };

        auto kept = eacp::Vector<std::uint32_t> {};

        for (auto first = 0; first < layer.skirtIndices.size(); first += 2)
        {
            auto from = layer.skirtIndices[first];
            auto to = layer.skirtIndices[first + 1];
            auto start = layer.points[(int) from];
            auto parts = piecesOf({start, layer.points[(int) to]});

            if (std::ranges::none_of(parts, isRemoved))
            {
                kept.add({from, to});
                continue;
            }

            for (auto& part: parts)
                if (!isRemoved(part))
                {
                    auto [a, b] = endsFrom(start, part.corners);
                    auto number = (std::uint32_t) layer.points.size();
                    layer.points.add({a, b});
                    kept.add({number, number + 1});
                }
        }

        layer.skirtIndices = std::move(kept);
    }

    // The part's ends, the one nearer to `start` first.
    static std::pair<PointXZ, PointXZ> endsFrom(PointXZ start, const Ring& part)
    {
        auto distanceFromStart = [&](PointXZ point)
        { return std::hypot(point.x - start.x, point.z - start.z); };

        auto [nearest, farthest] =
            std::ranges::minmax_element(part, {}, distanceFromStart);
        return {*nearest, *farthest};
    }

    PointXZ origin;
    const eacp::Vector<Ring>& shoreline;
    Centrelines tunnels;
    Centrelines bridges;
    Centrelines coast;
};
} // namespace

TunnelRoads::TunnelRoads(eacp::Vector<World::Ring> shorelineToUse)
    : shoreline(std::move(shorelineToUse))
{
}

void TunnelRoads::add(const World::Tile& tile)
{
    for (auto& street: tile.streets)
        if (street.roadClass == RoadClass::Tunnel)
            tunnels.add(street);
        else if (street.roadClass == RoadClass::Bridge)
            bridges.add(street);
}

void TunnelRoads::removeFrom(World::Tile& tile) const
{
    auto cut = TunnelCut {tile.key.origin(), shoreline, tunnels, bridges};

    if (!cut.hasTunnel())
        return;

    for (auto& layer: tile.ground)
        if (layer.surface == (int) World::Surface::Asphalt)
            cut.removeFrom(layer);
}
} // namespace blendiny::Shapes
