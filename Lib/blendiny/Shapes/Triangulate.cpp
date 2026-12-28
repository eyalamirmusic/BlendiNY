#include "Triangulate.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>

namespace blendiny::Shapes
{
namespace
{
using World::PointXZ;

struct Corner
{
    PointXZ point;
    std::uint32_t index = 0;
};

using Loop = eacp::Vector<Corner>;
using Triangle = std::array<PointXZ, 3>;

// a * b - c * d with the right sign, and 0 only when the products are equal. A plain
// subtraction is not: a compiler may fuse it with one of the products, which leaves
// that one unrounded.
double differenceOfProducts(double a, double b, double c, double d)
{
    constexpr auto roundingShare = 4.0 * std::numeric_limits<double>::epsilon();

    auto first = a * b;
    auto second = c * d;
    auto difference = first - second;

    if (std::abs(difference) > roundingShare * (std::abs(first) + std::abs(second)))
        return difference;

    return std::fma(a, b, -second) + std::fma(-c, d, second);
}

// Twice the area of abc, positive when it faces up.
double upwardArea(PointXZ a, PointXZ b, PointXZ c)
{
    auto abX = (double) b.x - a.x;
    auto abZ = (double) b.z - a.z;
    auto acX = (double) c.x - a.x;
    auto acZ = (double) c.z - a.z;

    return differenceOfProducts(abZ, acX, abX, acZ);
}

double upwardArea(const Loop& loop)
{
    auto area = 0.0;

    for (auto i = 2; i < loop.size(); ++i)
        area += upwardArea(loop[0].point, loop[i - 1].point, loop[i].point);

    return area;
}

const Corner& before(const Loop& loop, int position)
{
    return loop[position == 0 ? loop.size() - 1 : position - 1];
}

const Corner& after(const Loop& loop, int position)
{
    return loop[position + 1 == loop.size() ? 0 : position + 1];
}

enum class Facing
{
    Up,
    Down
};

Loop makeLoop(const World::Ring& ring, std::uint32_t firstIndex, Facing facing)
{
    auto loop = Loop {};
    loop.reserve(ring.getSize());

    for (auto i = 0; i < ring.size(); ++i)
        if (loop.empty() || loop.back().point != ring[i])
            loop.add({ring[i], firstIndex + (std::uint32_t) i});

    while (loop.size() > 1 && loop.back().point == loop.front().point)
        loop.getVector().pop_back();

    auto area = upwardArea(loop);

    if (area == 0.0)
        return {};

    if ((area < 0.0) == (facing == Facing::Up))
        std::reverse(loop.begin(), loop.end());

    return loop;
}

bool edgesCross(PointXZ a, PointXZ b, PointXZ c, PointXZ d)
{
    return upwardArea(a, b, c) * upwardArea(a, b, d) < 0.0
           && upwardArea(c, d, a) * upwardArea(c, d, b) < 0.0;
}

bool crosses(const Loop& loop, PointXZ start, PointXZ end)
{
    for (auto i = 0; i < loop.size(); ++i)
        if (edgesCross(start, end, loop[i].point, after(loop, i).point))
            return true;

    return false;
}

bool opensTowards(const Loop& loop, int position, PointXZ target)
{
    auto previous = before(loop, position).point;
    auto corner = loop[position].point;
    auto next = after(loop, position).point;

    auto insideArrival = upwardArea(previous, corner, target) >= 0.0;
    auto insideDeparture = upwardArea(corner, next, target) >= 0.0;

    return upwardArea(previous, corner, next) >= 0.0
               ? insideArrival && insideDeparture
               : insideArrival || insideDeparture;
}

double squaredDistance(PointXZ a, PointXZ b)
{
    auto x = (double) a.x - b.x;
    auto z = (double) a.z - b.z;

    return x * x + z * z;
}

struct Bridge
{
    int hole = 0;
    int holePosition = 0;
    int loopPosition = 0;
};

bool isOpen(const Loop& loop, const eacp::Vector<Loop>& holes, const Bridge& bridge)
{
    auto& hole = holes[bridge.hole];
    auto start = loop[bridge.loopPosition].point;
    auto end = hole[bridge.holePosition].point;

    if (start == end)
        return opensTowards(loop,
                            bridge.loopPosition,
                            before(hole, bridge.holePosition).point)
               && opensTowards(loop,
                               bridge.loopPosition,
                               after(hole, bridge.holePosition).point);

    auto isInTheWay = [&](const Loop& other) { return crosses(other, start, end); };

    return opensTowards(loop, bridge.loopPosition, end) && !isInTheWay(loop)
           && std::none_of(holes.begin(), holes.end(), isInTheWay);
}

template <typename Accept>
std::optional<Bridge> shortestBridge(const Loop& loop,
                                     const eacp::Vector<Loop>& holes,
                                     Accept&& accept)
{
    auto shortest = std::optional<Bridge> {};
    auto shortestDistance = std::numeric_limits<double>::infinity();

    for (auto h = 0; h < holes.size(); ++h)
        for (auto i = 0; i < holes[h].size(); ++i)
            for (auto j = 0; j < loop.size(); ++j)
            {
                auto distance = squaredDistance(holes[h][i].point, loop[j].point);
                auto bridge = Bridge {h, i, j};

                if (distance < shortestDistance && accept(bridge))
                {
                    shortest = bridge;
                    shortestDistance = distance;
                }
            }

    return shortest;
}

Loop joinAcross(const Loop& loop, const Loop& hole, const Bridge& bridge)
{
    auto joined = Loop {};
    joined.reserve(loop.getSize() + hole.getSize() + 2);

    for (auto i = 0; i <= bridge.loopPosition; ++i)
        joined.add(loop[i]);

    for (auto i = 0; i <= hole.size(); ++i)
        joined.add(hole[(bridge.holePosition + i) % hole.size()]);

    for (auto i = bridge.loopPosition; i < loop.size(); ++i)
        joined.add(loop[i]);

    return joined;
}

Loop joinHoles(Loop loop, eacp::Vector<Loop> holes)
{
    while (!holes.empty())
    {
        auto bridge = shortestBridge(loop,
                                     holes,
                                     [&](const Bridge& candidate)
                                     { return isOpen(loop, holes, candidate); });

        if (!bridge)
            bridge = shortestBridge(loop, holes, [](const Bridge&) { return true; });

        if (!bridge)
            break;

        loop = joinAcross(loop, holes[bridge->hole], *bridge);
        holes.erase(holes.begin() + bridge->hole);
    }

    return loop;
}

// Whether an edge from start, inside the triangle or on its border, runs into the
// triangle's interior.
bool entersTriangle(const Triangle& triangle, PointXZ start, PointXZ end)
{
    for (auto i = 0; i < 3; ++i)
    {
        auto a = triangle[i];
        auto b = triangle[(i + 1) % 3];
        auto side = upwardArea(a, b, start);

        if (side < 0.0 || (side == 0.0 && upwardArea(a, b, end) <= 0.0))
            return false;
    }

    return true;
}

Triangle triangleAt(const Loop& loop, int position)
{
    return {before(loop, position).point,
            loop[position].point,
            after(loop, position).point};
}

double areaAt(const Loop& loop, int position)
{
    auto [a, b, c] = triangleAt(loop, position);
    return upwardArea(a, b, c);
}

bool canClip(const Loop& loop, int position)
{
    auto area = areaAt(loop, position);

    if (area <= 0.0)
        return area == 0.0;

    auto triangle = triangleAt(loop, position);

    for (auto i = 0; i < loop.size(); ++i)
    {
        auto point = loop[i].point;

        if (entersTriangle(triangle, point, before(loop, i).point)
            || entersTriangle(triangle, point, after(loop, i).point))
            return false;
    }

    return true;
}

int flattestCorner(const Loop& loop)
{
    auto flattest = 0;

    for (auto i = 1; i < loop.size(); ++i)
        if (std::abs(areaAt(loop, i)) < std::abs(areaAt(loop, flattest)))
            flattest = i;

    return flattest;
}

eacp::Vector<std::uint32_t> clipEars(Loop loop)
{
    auto indices = eacp::Vector<std::uint32_t> {};
    indices.reserve(loop.getSize() * 3);

    auto position = 0;
    auto cornersRefused = 0;

    while (loop.size() >= 3)
    {
        position %= loop.size();

        // Only a loop that crosses itself has no ear.
        if (cornersRefused == loop.size())
            position = flattestCorner(loop);
        else if (!canClip(loop, position))
        {
            ++position;
            ++cornersRefused;
            continue;
        }

        if (areaAt(loop, position) > 0.0)
            indices.add({before(loop, position).index,
                         loop[position].index,
                         after(loop, position).index});

        loop.erase(loop.begin() + position);
        ++position;
        cornersRefused = 0;
    }

    return indices;
}
} // namespace

eacp::Vector<std::uint32_t> triangulate(const World::Ring& outline,
                                        const eacp::Vector<World::Ring>& holes)
{
    auto loop = makeLoop(outline, 0, Facing::Up);

    if (loop.empty())
        return {};

    auto holeLoops = eacp::Vector<Loop> {};
    auto firstIndex = (std::uint32_t) outline.size();

    for (auto& hole: holes)
    {
        if (auto holeLoop = makeLoop(hole, firstIndex, Facing::Down);
            !holeLoop.empty())
            holeLoops.add(std::move(holeLoop));

        firstIndex += (std::uint32_t) hole.size();
    }

    return clipEars(joinHoles(std::move(loop), std::move(holeLoops)));
}
} // namespace blendiny::Shapes
