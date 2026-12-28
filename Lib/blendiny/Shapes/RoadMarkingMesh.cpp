#include "RoadMarkingMesh.h"

#include "GroundMesh.h"

#include <blendiny/World/Angles.h>
#include <blendiny/World/Surface.h>

#include <ea_data_structures/Structures/StaticVector.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>
#include <optional>

// The layout of crosswalks, stop lines, dashes and lanes is ported from Blendi's
// city/markings.js, under the MIT license: see THIRD_PARTY.md.
namespace blendiny::Shapes
{
namespace
{
constexpr auto paintHeightAboveRoad = 0.0016f;

constexpr auto barWidth = 0.3048;
constexpr auto halfBarWidth = barWidth / 2.0;
constexpr auto infinity = std::numeric_limits<double>::infinity();

struct PlanePoint
{
    double x = 0.0;
    double z = 0.0;
};

// Metres along a marking's local z axis and across it, along its local x axis.
struct StreetPoint
{
    double along = 0.0;
    double across = 0.0;
};

struct StreetFrame
{
    explicit StreetFrame(const World::RoadMarking& marking)
        : centre {marking.centre.x, marking.centre.z}
    {
        auto axis = World::localZAxis(marking.yaw);
        direction = {axis.x, axis.z};
    }

    PlanePoint toWorld(StreetPoint point) const
    {
        return {centre.x + direction.x * point.along + direction.z * point.across,
                centre.z + direction.z * point.along - direction.x * point.across};
    }

    StreetPoint toStreet(PlanePoint point) const
    {
        auto x = point.x - centre.x;
        auto z = point.z - centre.z;
        return {x * direction.x + z * direction.z,
                x * direction.z - z * direction.x};
    }

    StreetFrame movedTo(PlanePoint newCentre) const
    {
        auto moved = *this;
        moved.centre = newCentre;
        return moved;
    }

    PlanePoint centre;
    PlanePoint direction;
};

struct PlaneBox
{
    void add(PlanePoint point)
    {
        lowest = {std::min(lowest.x, point.x), std::min(lowest.z, point.z)};
        highest = {std::max(highest.x, point.x), std::max(highest.z, point.z)};
    }

    bool touches(const PlaneBox& other) const
    {
        return lowest.x <= other.highest.x && highest.x >= other.lowest.x
               && lowest.z <= other.highest.z && highest.z >= other.lowest.z;
    }

    PlanePoint lowest {infinity, infinity};
    PlanePoint highest {-infinity, -infinity};
};

PlanePoint worldPointOf(const World::Tile& tile, World::PointXZ point)
{
    auto origin = tile.key.origin();
    return {(double) origin.x + point.x, (double) origin.z + point.z};
}

// Covers every place that fitting a tile's own markings can ask about.
PlaneBox surveyedAreaOf(const World::Tile& tile)
{
    constexpr auto margin = 40.0;
    constexpr auto farCorner = (double) World::TileKey::sizeInMetres + margin;

    auto origin = tile.key.origin();
    auto area = PlaneBox {};
    area.add({origin.x - margin, origin.z - margin});
    area.add({origin.x + farCorner, origin.z + farCorner});
    return area;
}

class SurfaceMap
{
public:
    explicit SurfaceMap(const PlaneBox& areaToCover)
        : area(areaToCover)
        , cells(cellsPerSide * cellsPerSide)
    {
    }

    void add(const std::array<PlanePoint, 3>& corners, int surface)
    {
        auto box = PlaneBox {};

        for (auto& corner: corners)
            box.add(corner);

        if (!box.touches(area))
            return;

        auto index = triangles.size();
        triangles.add(SurfaceTriangle {corners, surface, groundLevelOf(surface)});

        auto first = cellAt(box.lowest);
        auto last = cellAt(box.highest);

        for (auto row = first.row; row <= last.row; ++row)
            for (auto column = first.column; column <= last.column; ++column)
                cells[row * cellsPerSide + column].add(index);
    }

    // The highest surface at `point`, or nothing where there is none.
    std::optional<World::Surface> surfaceAt(PlanePoint point) const
    {
        auto cell = cellAt(point);
        auto* highest = (const SurfaceTriangle*) nullptr;

        for (auto index: cells[cell.row * cellsPerSide + cell.column])
        {
            auto& triangle = triangles[index];

            if ((highest == nullptr || triangle.level > highest->level)
                && triangle.contains(point))
                highest = &triangle;
        }

        if (highest == nullptr)
            return {};

        return (World::Surface) highest->surface;
    }

    bool isRoadOrUnknown(PlanePoint point) const
    {
        return surfaceAt(point).value_or(World::Surface::Asphalt)
               == World::Surface::Asphalt;
    }

private:
    static constexpr auto cellsPerSide = 24;

    struct SurfaceTriangle
    {
        bool contains(PlanePoint point) const
        {
            auto isLeftOfAny = false;
            auto isRightOfAny = false;

            for (auto side = 0; side < 3; ++side)
            {
                auto& from = corners[(std::size_t) side];
                auto& to = corners[(std::size_t) (side + 1) % 3];
                auto cross = (to.x - from.x) * (point.z - from.z)
                             - (to.z - from.z) * (point.x - from.x);
                isLeftOfAny = isLeftOfAny || cross < 0.0;
                isRightOfAny = isRightOfAny || cross > 0.0;
            }

            return !(isLeftOfAny && isRightOfAny);
        }

        std::array<PlanePoint, 3> corners;
        int surface = 0;
        float level = 0.f;
    };

    struct Cell
    {
        int column = 0;
        int row = 0;
    };

    Cell cellAt(PlanePoint point) const
    {
        auto indexOf = [](double position, double lowest, double highest)
        {
            auto proportion = (position - lowest) / (highest - lowest);
            return (int) std::clamp(
                proportion * cellsPerSide, 0.0, cellsPerSide - 1.0);
        };

        return {indexOf(point.x, area.lowest.x, area.highest.x),
                indexOf(point.z, area.lowest.z, area.highest.z)};
    }

    PlaneBox area;
    eacp::Vector<SurfaceTriangle> triangles;
    eacp::Vector<eacp::Vector<int>> cells;
};

struct RoadEdge
{
    PlanePoint from;
    PlanePoint to;

    // Otherwise it is only where the asphalt ends, or meets more asphalt.
    bool isKerb = false;
};

bool hasKerbsThatStopPaint(int surface)
{
    return surface != (int) World::Surface::Asphalt
           && surface != (int) World::Surface::Land
           && surface != (int) World::Surface::Park
           && surface != (int) World::Surface::Trail;
}

bool liesOnTileBorder(World::PointXZ from, World::PointXZ to)
{
    constexpr auto farSide = (float) World::TileKey::sizeInMetres;

    return (from.x == to.x && (from.x == 0.f || from.x == farSide))
           || (from.z == to.z && (from.z == 0.f || from.z == farSide));
}

// The sides that an odd number of the layer's triangles have.
eacp::Vector<std::uint64_t> outlineSidesOf(const World::GroundLayer& layer)
{
    auto sides = eacp::Vector<std::uint64_t> {};
    sides.reserve(layer.triangleIndices.size());

    for (auto first = 0; first + 2 < layer.triangleIndices.size(); first += 3)
        for (auto side = 0; side < 3; ++side)
        {
            auto from = layer.triangleIndices[first + side];
            auto to = layer.triangleIndices[first + (side + 1) % 3];
            auto lower = std::min(from, to);
            auto higher = std::max(from, to);
            sides.add((std::uint64_t) lower << 32 | higher);
        }

    std::sort(sides.begin(), sides.end());

    auto outline = eacp::Vector<std::uint64_t> {};

    for (auto side: sides)
    {
        if (!outline.empty() && outline.back() == side)
            outline.pop_back();
        else
            outline.add(side);
    }

    return outline;
}

// What a crosswalk or stop line covers, for others to keep clear of.
struct ReservedPaint
{
    StreetFrame frame;
    double halfLength = 0.0;
    double halfWidth = 0.0;
    double skew = 0.0;
    bool isStopBar = false;
    bool isInNeighbour = false;
};

struct Range
{
    double lowest = 0.0;
    double highest = 0.0;
};

struct StreetExtent
{
    double lowest = -infinity;
    double highest = infinity;

    // Where a bar would touch the edge of an asphalt triangle, so that its ends
    // need checking.
    eacp::Vector<Range> uncertain;
};

class RoadSurvey
{
public:
    RoadSurvey(const World::Tile& tile,
               const eacp::Vector<const World::Tile*>& neighbours)
        : area(surveyedAreaOf(tile))
        , surfaces(area)
    {
        addGround(tile);
        addReservations(tile, false);

        for (auto* neighbour: neighbours)
        {
            addGround(*neighbour);
            addReservations(*neighbour, true);
        }
    }

    // How far across the street a marking can reach before it meets a kerb.
    StreetExtent extentAcross(const StreetFrame& frame,
                              double skew,
                              double halfLength,
                              double halfWidth) const
    {
        constexpr auto searchBeyond = 8.5;
        constexpr auto uncertaintyMargin = 0.161;
        constexpr auto clearOfAnyKerb = 0.256;
        constexpr auto clearOfCrossedKerb = 0.617;

        auto extent = StreetExtent {};
        auto firstCrossed = -infinity;
        auto lastCrossed = infinity;

        auto searchBox = PlaneBox {};
        auto reach = halfWidth + searchBeyond;

        for (auto along: {-halfLength, halfLength})
            for (auto across: {-reach, reach})
                searchBox.add(frame.toWorld({along + across * skew, across}));

        for (auto& edge: edges)
        {
            auto edgeBox = PlaneBox {};
            edgeBox.add(edge.from);
            edgeBox.add(edge.to);

            if (!edgeBox.touches(searchBox))
                continue;

            auto from = frame.toStreet(edge.from);
            auto to = frame.toStreet(edge.to);
            from.along -= skew * from.across;
            to.along -= skew * to.across;

            if (std::min(from.along, to.along) > halfLength
                || std::max(from.along, to.along) < -halfLength)
                continue;

            auto acrossPerAlong =
                from.along == to.along
                    ? 0.0
                    : (to.across - from.across) / (to.along - from.along);

            auto acrossWithinPaint = [&](StreetPoint point)
            {
                auto along = std::clamp(point.along, -halfLength, halfLength);
                return point.across + (along - point.along) * acrossPerAlong;
            };

            auto [lowest, highest] =
                std::minmax({acrossWithinPaint(from), acrossWithinPaint(to)});

            if (!edge.isKerb)
            {
                extent.uncertain.add(
                    Range {lowest - uncertaintyMargin, highest + uncertaintyMargin});
                continue;
            }

            if ((from.along < 0.0) != (to.along < 0.0))
            {
                auto crossing = from.across - from.along * acrossPerAlong;

                if (crossing > 0.0)
                    lastCrossed = std::min(lastCrossed, crossing);
                else
                    firstCrossed = std::max(firstCrossed, crossing);
            }

            if (lowest > 0.0)
                extent.highest = std::min(extent.highest, lowest);
            else if (highest < 0.0)
                extent.lowest = std::max(extent.lowest, highest);
            else
                return {0.0, 0.0, extent.uncertain};
        }

        extent.lowest = std::max(extent.lowest + clearOfAnyKerb,
                                 firstCrossed + clearOfCrossedKerb);
        extent.highest = std::min(extent.highest - clearOfAnyKerb,
                                  lastCrossed - clearOfCrossedKerb);
        return extent;
    }

    PlaneBox area;
    SurfaceMap surfaces;
    eacp::Vector<RoadEdge> edges;
    eacp::Vector<ReservedPaint> reservations;

private:
    void addGround(const World::Tile& tile)
    {
        for (auto& layer: tile.ground)
        {
            addTriangles(tile, layer);

            if (layer.surface == (int) World::Surface::Asphalt)
                addOutline(tile, layer);
            else if (hasKerbsThatStopPaint(layer.surface))
                addKerbs(tile, layer);
        }
    }

    void addTriangles(const World::Tile& tile, const World::GroundLayer& layer)
    {
        for (auto first = 0; first + 2 < layer.triangleIndices.size(); first += 3)
        {
            auto cornerAt = [&](int corner)
            {
                auto index = (int) layer.triangleIndices[first + corner];
                return worldPointOf(tile, layer.points[index]);
            };

            surfaces.add({cornerAt(0), cornerAt(1), cornerAt(2)}, layer.surface);
        }
    }

    void addOutline(const World::Tile& tile, const World::GroundLayer& layer)
    {
        for (auto side: outlineSidesOf(layer))
        {
            auto& from = layer.points[(int) (side >> 32)];
            auto& to = layer.points[(int) (side & 0xffffffff)];

            if (!liesOnTileBorder(from, to))
                addEdge(tile, from, to, false);
        }
    }

    void addKerbs(const World::Tile& tile, const World::GroundLayer& layer)
    {
        for (auto first = 0; first + 1 < layer.skirtIndices.size(); first += 2)
            addEdge(tile,
                    layer.points[(int) layer.skirtIndices[first]],
                    layer.points[(int) layer.skirtIndices[first + 1]],
                    true);
    }

    void addEdge(const World::Tile& tile,
                 World::PointXZ from,
                 World::PointXZ to,
                 bool isKerb)
    {
        auto edge =
            RoadEdge {worldPointOf(tile, from), worldPointOf(tile, to), isKerb};
        auto box = PlaneBox {};
        box.add(edge.from);
        box.add(edge.to);

        if (box.touches(area))
            edges.add(edge);
    }

    void addReservations(const World::Tile& tile, bool isNeighbour)
    {
        constexpr auto crosswalkMargin = 0.12;
        constexpr auto widthMargin = 0.1;
        constexpr auto stopBarHalfLength = 0.418;

        for (auto& marking: tile.roadMarkings)
        {
            auto isStopBar = marking.type == World::MarkingType::StopBar;

            if (!isStopBar && marking.type != World::MarkingType::Crosswalk)
                continue;

            auto box = PlaneBox {};
            box.add({marking.centre.x, marking.centre.z});

            if (!box.touches(area))
                continue;

            reservations.add(ReservedPaint {
                .frame = StreetFrame {marking},
                .halfLength = isStopBar ? stopBarHalfLength
                                        : marking.length / 2.0 + crosswalkMargin,
                .halfWidth = marking.width / 2.0 + widthMargin,
                .skew = marking.skew,
                .isStopBar = isStopBar,
                .isInNeighbour = isNeighbour});
        }
    }
};

// Relative to a marking's frame.
struct StrokeShape
{
    StreetPoint centre {};
    double length = 0.0;
    double width = 0.0;
    PaintSymbol symbol = PaintSymbol::None;
};

class CrosswalkFitter
{
public:
    CrosswalkFitter(const World::RoadMarking& marking, RoadSurvey& surveyToUse)
        : survey(surveyToUse)
        , frame(marking)
        , skew(marking.skew)
        , halfWidth(marking.width / 2.0)
        , halfLength(marking.length / 2.0)
    {
        findPaintNearby();
    }

    // The centres of the outermost bars, unless some bar had no room.
    template <typename Submit>
    std::optional<Range> forEachBar(const Submit& submit)
    {
        constexpr auto lengthMargin = 0.057;
        constexpr auto narrowestCrosswalk = 1.49;
        constexpr auto barSpacing = 0.9144;

        if (!isRoad({0.0, 0.0}))
            return {};

        auto extent =
            survey.extentAcross(frame, skew, halfLength + lengthMargin, halfWidth);
        auto lowest = -landingOn(-1.0, -extent.lowest);
        auto highest = landingOn(1.0, extent.highest);

        if (highest - lowest < narrowestCrosswalk)
            return {};

        auto numGaps =
            std::max(2, (int) std::round((highest - lowest) / barSpacing));
        auto isWhole = true;

        for (auto bar = 0; bar <= numGaps; ++bar)
        {
            auto across = std::lerp(lowest, highest, (double) bar / numGaps);
            isWhole = submitBar(across, extent, submit) && isWhole;
        }

        return isWhole ? std::optional {Range {lowest, highest}} : std::nullopt;
    }

private:
    static double longestExtension(double crosswalkSkew)
    {
        return std::abs(crosswalkSkew) < 0.12 ? 8.0 : 4.0;
    }

    StreetPoint onSkewedLine(double across) const { return {across * skew, across}; }

    bool isRoad(StreetPoint point) const
    {
        return survey.surfaces.isRoadOrUnknown(frame.toWorld(point));
    }

    void findPaintNearby()
    {
        constexpr auto farthestGap = 13.0;

        for (auto& paint: survey.reservations)
        {
            auto x = frame.centre.x - paint.frame.centre.x;
            auto z = frame.centre.z - paint.frame.centre.z;
            auto reach = halfWidth + paint.halfWidth + farthestGap;

            if ((x != 0.0 || z != 0.0) && x * x + z * z < reach * reach)
                nearby.add(paint);
        }
    }

    // How far a neighbouring tile's crosswalk will reach on the side where
    // `across` is, or nothing if that leaves `beyond` clear.
    std::optional<double> futureHalfWidthOf(const ReservedPaint& paint,
                                            double across,
                                            double beyond) const
    {
        constexpr auto clearance = 0.24;

        auto extent = survey.extentAcross(paint.frame,
                                          paint.skew,
                                          paint.halfLength - 0.063,
                                          paint.halfWidth - 0.1);
        auto reach = across > 0.0 ? extent.highest : -extent.lowest;

        if (reach > paint.halfWidth + longestExtension(paint.skew)
            || beyond > reach + clearance)
            return {};

        return reach + clearance;
    }

    bool isReserved(StreetPoint point) const
    {
        constexpr auto halfWidthWithMargin = 0.16;
        constexpr auto insideOwnWidth = 0.157;
        constexpr auto farthestExtension = 8.4;

        auto world = frame.toWorld(point);

        for (auto& paint: nearby)
        {
            auto local = paint.frame.toStreet(world);
            auto& own = frame.direction;
            auto& other = paint.frame.direction;
            auto alignment = own.x * other.x + own.z * other.z;
            auto turn = own.x * other.z - own.z * other.x;

            auto paintHalfWidth = paint.halfWidth;
            auto beyond = std::abs(local.across) - halfLength * std::abs(turn)
                          - halfWidthWithMargin * std::abs(alignment);

            if (beyond > paintHalfWidth)
            {
                auto canReachHere =
                    paint.isInNeighbour && !paint.isStopBar
                    && std::abs(point.across) >= halfWidth - insideOwnWidth
                    && beyond <= paintHalfWidth + farthestExtension;

                if (!canReachHere)
                    continue;

                auto future = futureHalfWidthOf(paint, local.across, beyond);

                if (!future)
                    continue;

                paintHalfWidth = *future;
            }

            auto x = world.x - paint.frame.centre.x;
            auto z = world.z - paint.frame.centre.z;
            auto skewedAlignment = std::abs(alignment - paint.skew * turn);
            auto skewedTurn = std::abs(turn + paint.skew * alignment);

            auto overlaps =
                std::abs(local.along - paint.skew * local.across)
                    <= paint.halfLength + halfLength * skewedAlignment
                           + halfWidthWithMargin * skewedTurn
                && std::abs(x * own.x + z * own.z)
                       <= halfLength + paint.halfLength * std::abs(alignment)
                              + paintHalfWidth * skewedTurn
                && std::abs(x * own.z - z * own.x)
                       <= halfWidthWithMargin + paint.halfLength * std::abs(turn)
                              + paintHalfWidth * skewedAlignment;

            if (overlaps)
                return true;
        }

        return false;
    }

    // Where the crosswalk ends on one side, given the clear distance there.
    double landingOn(double side, double clearDistance) const
    {
        constexpr auto step = 0.83;

        if (clearDistance < halfWidth - 0.38)
            return clearDistance;

        if (clearDistance > halfWidth + longestExtension(skew) + 0.1)
            return halfWidth - 0.423;

        for (auto distance = halfWidth - 0.095; distance < clearDistance + 0.82;
             distance += step)
        {
            auto reached = std::min(distance, clearDistance);
            auto middle = onSkewedLine(reached * side);

            auto isOpen = !isReserved(middle)
                          && isRoad({middle.along - halfLength, middle.across})
                          && isRoad({middle.along + halfLength, middle.across})
                          && isRoad(middle);

            if (!isOpen)
                return std::max(halfWidth - 0.42, reached - 0.71);
        }

        return clearDistance;
    }

    bool isBarOnRoad(double along, double across) const
    {
        return isRoad({along, across - halfBarWidth})
               && isRoad({along, across + halfBarWidth});
    }

    // Whether the bar had room.
    template <typename Submit>
    bool submitBar(double across, const StreetExtent& extent, const Submit& submit)
    {
        constexpr auto shorteningAtEdges = 0.18;
        constexpr auto shortestBar = 2.43;

        auto middle = onSkewedLine(across);

        if (isReserved(middle))
            return false;

        auto start = middle.along - halfLength;
        auto end = middle.along + halfLength;

        auto isUncertain = std::any_of(
            extent.uncertain.begin(),
            extent.uncertain.end(),
            [&](const Range& range)
            { return across >= range.lowest && across <= range.highest; });

        if (isUncertain)
        {
            if (!isBarOnRoad(start, across))
                start += shorteningAtEdges;

            if (!isBarOnRoad(end, across))
                end -= shorteningAtEdges;

            if (!isBarOnRoad(start, across) || !isBarOnRoad(end, across)
                || !isBarOnRoad(std::midpoint(start, end), across))
                return false;
        }

        if (end - start < shortestBar)
            return false;

        submit(StrokeShape {
            {std::midpoint(start, end), across}, end - start, barWidth});

        if (std::abs(across) > halfWidth - 0.153)
            survey.reservations.add(
                ReservedPaint {.frame = frame.movedTo(frame.toWorld(middle)),
                               .halfLength = halfLength + 0.071,
                               .halfWidth = 0.23});

        return true;
    }

    RoadSurvey& survey;
    StreetFrame frame;
    double skew = 0.0;
    double halfWidth = 0.0;
    double halfLength = 0.0;
    eacp::Vector<ReservedPaint> nearby;
};

constexpr auto stopBarLength = 0.6096;
constexpr auto stopBarSetback = 0.1098;

// Split streets can carry two stop lines for one approach; the longer one wins.
bool isCoveredByLongerStopBar(const StreetFrame& bar,
                              double halfWidth,
                              const RoadSurvey& survey)
{
    constexpr auto halfLength = stopBarLength / 2.0;
    constexpr auto reservedMargin = 0.1;

    for (auto& paint: survey.reservations)
    {
        if (!paint.isStopBar || paint.halfWidth <= halfWidth + reservedMargin)
            continue;

        auto other =
            paint.frame.movedTo(paint.frame.toWorld({-stopBarSetback, 0.0}));
        auto otherHalfWidth = paint.halfWidth - reservedMargin;

        auto fromOwn = bar.toStreet(other.centre);
        auto fromOther = other.toStreet(bar.centre);
        auto& own = bar.direction;
        auto alignment =
            std::abs(own.x * other.direction.x + own.z * other.direction.z);
        auto turn = std::abs(own.z * other.direction.x - own.x * other.direction.z);
        auto reachAlong = halfLength * (1.0 + alignment);

        auto overlaps =
            std::abs(fromOwn.along) <= reachAlong + otherHalfWidth * turn
            && std::abs(fromOwn.across)
                   <= halfWidth + otherHalfWidth * alignment + halfLength * turn
            && std::abs(fromOther.along) <= reachAlong + halfWidth * turn
            && std::abs(fromOther.across)
                   <= otherHalfWidth + halfWidth * alignment + halfLength * turn;

        if (overlaps)
            return true;
    }

    return false;
}

std::optional<StrokeShape> fittedStopBar(const World::RoadMarking& marking,
                                         const RoadSurvey& survey)
{
    constexpr auto halfLengthWithMargin = 0.325;
    constexpr auto shorteningAtEdges = 0.17;
    constexpr auto narrowestStopBar = 1.52;

    auto markingFrame = StreetFrame {marking};
    auto frame = markingFrame.movedTo(markingFrame.toWorld({-stopBarSetback, 0.0}));
    auto halfWidth = marking.width / 2.0;
    auto surface = survey.surfaces.surfaceAt(frame.centre);

    if (surface.value_or(World::Surface::Asphalt) != World::Surface::Asphalt
        || isCoveredByLongerStopBar(frame, halfWidth, survey))
        return {};

    auto extent = survey.extentAcross(frame, 0.0, halfLengthWithMargin, halfWidth);
    auto lowest = std::max(extent.lowest, -halfWidth);
    auto highest = std::min(extent.highest, halfWidth);

    if (surface && !extent.uncertain.empty())
    {
        auto isOnRoad = [&](double across)
        {
            for (auto along: {-stopBarLength / 2.0, 0.0, stopBarLength / 2.0})
                if (survey.surfaces.surfaceAt(frame.toWorld({along, across}))
                    != World::Surface::Asphalt)
                    return false;

            return true;
        };

        if (!isOnRoad(lowest))
            lowest += shorteningAtEdges;

        if (!isOnRoad(highest))
            highest -= shorteningAtEdges;

        if (!isOnRoad(lowest) || !isOnRoad(highest))
            return {};
    }

    if (highest - lowest <= narrowestStopBar)
        return {};

    return StrokeShape {{-stopBarSetback, std::midpoint(lowest, highest)},
                        stopBarLength,
                        highest - lowest};
}

// Blendi's paint variety: the same marking always gets the same tones.
class PaintVariety
{
public:
    explicit PaintVariety(const World::RoadMarking& marking)
        : state((std::uint32_t) std::llround(marking.centre.x * 1000.0
                                             + marking.centre.z * 817.0))
        , isPlainStroke(marking.type == World::MarkingType::SolidLine)
    {
        constexpr auto plainStrokeAge = 0.27f;
        constexpr auto typicalWearOfTheStreet = 0.5f;

        auto use = (float) ((state ^ (state >> 13)) % 251) / 251.f;
        age = isPlainStroke ? plainStrokeAge
                            : 0.57f * use + 0.43f * typicalWearOfTheStreet;
    }

    float nextTone()
    {
        constexpr auto plainStrokeTone = 0.927f;

        if (isPlainStroke)
            return plainStrokeTone;

        state = state * 1664525u + 1013904223u;
        return 0.75f + (float) (state >> 24) * 0.00091f;
    }

    float age = 0.f;

private:
    std::uint32_t state = 0;
    bool isPlainStroke = false;
};

// Terrain is flat between whole columns, whole rows and the diagonals where
// column + row is whole.
enum class CreaseFamily
{
    Columns,
    Rows,
    Diagonals
};

constexpr auto creaseFamilies =
    std::array {CreaseFamily::Columns, CreaseFamily::Rows, CreaseFamily::Diagonals};

struct PaintCorner
{
    double cellsAcross(CreaseFamily family) const
    {
        if (family == CreaseFamily::Columns)
            return column;

        if (family == CreaseFamily::Rows)
            return row;

        return column + row;
    }

    StreetPoint inStroke;

    // In terrain cells from the grid's corner.
    double column = 0.0;
    double row = 0.0;
};

PaintCorner
    interpolate(const PaintCorner& from, const PaintCorner& to, double proportion)
{
    return {{std::lerp(from.inStroke.along, to.inStroke.along, proportion),
             std::lerp(from.inStroke.across, to.inStroke.across, proportion)},
            std::lerp(from.column, to.column, proportion),
            std::lerp(from.row, to.row, proportion)};
}

// A rectangle gains at most two corners from each family of creases.
constexpr auto maxPaintCorners = 12;
using PaintPiece = EA::StaticVector<PaintCorner, maxPaintCorners>;

// In terrain cells.
Range extentAcross(const PaintPiece& piece, CreaseFamily family)
{
    auto extent = Range {infinity, -infinity};

    for (auto& corner: piece)
    {
        extent.lowest = std::min(extent.lowest, corner.cellsAcross(family));
        extent.highest = std::max(extent.highest, corner.cellsAcross(family));
    }

    return extent;
}

// The part of a convex piece on one side of a crease: before it when `sign` is 1,
// after it when -1.
PaintPiece partBeside(const PaintPiece& piece,
                      CreaseFamily family,
                      double crease,
                      double sign)
{
    auto part = PaintPiece {};
    auto previous = piece[piece.size() - 1];
    auto previousSide = (previous.cellsAcross(family) - crease) * sign;

    for (auto& corner: piece)
    {
        auto side = (corner.cellsAcross(family) - crease) * sign;

        if ((previousSide < 0.0 && side > 0.0) || (previousSide > 0.0 && side < 0.0))
            part.add(
                interpolate(previous, corner, previousSide / (previousSide - side)));

        if (side <= 0.0)
            part.add(corner);

        previous = corner;
        previousSide = side;
    }

    return part;
}

template <typename Submit>
void cutAlongCreases(PaintPiece piece,
                     double tolerance,
                     const Submit& submit,
                     std::size_t familyIndex = 0)
{
    if (piece.size() < 3)
        return;

    if (familyIndex == creaseFamilies.size())
    {
        submit(piece);
        return;
    }

    auto family = creaseFamilies[familyIndex];
    auto [lowest, highest] = extentAcross(piece, family);

    for (auto crease = std::floor(lowest + tolerance) + 1.0;
         crease < highest - tolerance;
         crease += 1.0)
    {
        cutAlongCreases(partBeside(piece, family, crease, 1.0),
                        tolerance,
                        submit,
                        familyIndex + 1);
        piece = partBeside(piece, family, crease, -1.0);
    }

    cutAlongCreases(piece, tolerance, submit, familyIndex + 1);
}

class PaintDraper
{
public:
    PaintDraper(RoadMarkingMesh& meshToFill,
                const World::Terrain& terrainToUse,
                float levelToUse = paintLevel())
        : mesh(meshToFill)
        , terrain(terrainToUse)
        , level(levelToUse)
    {
    }

    void addStroke(const StreetFrame& markingFrame,
                   const StrokeShape& shape,
                   PaintKind paint,
                   PaintVariety& variety)
    {
        if (shape.length <= 0.0 || shape.width <= 0.0)
            return;

        auto frame = markingFrame.movedTo(markingFrame.toWorld(shape.centre));
        auto halfLength = shape.length / 2.0;
        auto halfWidth = shape.width / 2.0;

        auto rectangle = PaintPiece {};
        rectangle.add(cornerAt(frame, {-halfLength, -halfWidth}));
        rectangle.add(cornerAt(frame, {halfLength, -halfWidth}));
        rectangle.add(cornerAt(frame, {halfLength, halfWidth}));
        rectangle.add(cornerAt(frame, {-halfLength, halfWidth}));

        drape(frame, rectangle);

        auto centre =
            World::PointXZ {(float) frame.centre.x, (float) frame.centre.z};

        mesh.strokes.add(PaintStroke {.paint = paint,
                                      .symbol = shape.symbol,
                                      .centreX = centre.x,
                                      .centreY = terrain.heightAt(centre) + level,
                                      .centreZ = centre.z,
                                      .length = (float) shape.length,
                                      .width = (float) shape.width,
                                      .directionX = (float) frame.direction.x,
                                      .directionZ = (float) frame.direction.z,
                                      .centreAcross = (float) shape.centre.across,
                                      .tone = variety.nextTone(),
                                      .age = variety.age});
    }

private:
    PaintCorner cornerAt(const StreetFrame& frame, StreetPoint point) const
    {
        auto world = frame.toWorld(point);
        auto origin = terrain.origin();
        auto spacing = (double) terrain.spacing();
        return {
            point, (world.x - origin.x) / spacing, (world.z - origin.z) / spacing};
    }

    struct Cut
    {
        CreaseFamily family = CreaseFamily::Columns;
        double crease = 0.0;
        double gain = -1.0;
    };

    // Cuts only where the paint would otherwise leave the terrain.
    void drape(const StreetFrame& frame, const PaintPiece& piece)
    {
        if (piece.size() < 3)
            return;

        auto cut = followsTerrain(piece) ? std::nullopt : bestCutOf(piece);

        if (!cut)
        {
            addPiece(frame, piece);
            return;
        }

        for (auto sign: {1.0, -1.0})
            drape(frame, partBeside(piece, cut->family, cut->crease, sign));
    }

    bool followsTerrain(const PaintPiece& piece) const
    {
        for (auto corner = 2; corner < piece.size(); ++corner)
            if (!followsTerrain(piece[0], piece[corner - 1], piece[corner]))
                return false;

        return true;
    }

    // Both surfaces are flat between the creases, so the corners of the parts say
    // it all.
    bool followsTerrain(const PaintCorner& a,
                        const PaintCorner& b,
                        const PaintCorner& c) const
    {
        constexpr auto largestGapInMetres = 0.002;
        constexpr auto smallestArea = 1e-9;

        auto crossOf = [&](const PaintCorner& to, const PaintCorner& other)
        {
            return (to.column - a.column) * (other.row - a.row)
                   - (to.row - a.row) * (other.column - a.column);
        };

        auto whole = crossOf(b, c);

        if (std::abs(whole) < smallestArea)
            return true;

        auto heightAtA = (double) heightAtSample(a.column, a.row);
        auto riseToB = heightAtSample(b.column, b.row) - heightAtA;
        auto riseToC = heightAtSample(c.column, c.row) - heightAtA;

        auto triangle = PaintPiece {};
        triangle.add(a);
        triangle.add(b);
        triangle.add(c);

        auto follows = true;

        auto checkPart = [&](const PaintPiece& part)
        {
            for (auto& corner: part)
            {
                auto painted =
                    heightAtA
                    + (crossOf(corner, c) * riseToB + crossOf(b, corner) * riseToC)
                          / whole;
                auto gap = painted - heightAtSample(corner.column, corner.row);
                follows = follows && std::abs(gap) <= largestGapInMetres;
            }
        };

        cutAlongCreases(triangle, cutTolerance(), checkPart);
        return follows;
    }

    // Along the crease where the terrain bends the piece most.
    std::optional<Cut> bestCutOf(const PaintPiece& piece) const
    {
        auto best = std::optional<Cut> {};

        for (auto family: creaseFamilies)
        {
            auto [lowest, highest] = extentAcross(piece, family);

            for (auto crease = std::floor(lowest + cutTolerance()) + 1.0;
                 crease < highest - cutTolerance();
                 crease += 1.0)
            {
                auto reach = std::min(crease - lowest, highest - crease);
                auto gain = reach * bendAcross(piece, family, crease);

                if (!best || gain > best->gain)
                    best = Cut {family, crease, gain};
            }
        }

        return best;
    }

    // Where the crease passes through the middle of the piece.
    double
        bendAcross(const PaintPiece& piece, CreaseFamily family, double crease) const
    {
        constexpr auto step = 0.1;

        auto column = 0.0;
        auto row = 0.0;
        auto numOnCrease = 0;

        for (auto& corner: partBeside(piece, family, crease, 1.0))
            if (std::abs(corner.cellsAcross(family) - crease) < 1e-9)
            {
                column += corner.column;
                row += corner.row;
                ++numOnCrease;
            }

        if (numOnCrease == 0)
            return 0.0;

        column /= numOnCrease;
        row /= numOnCrease;

        auto stepAcross = family == CreaseFamily::Diagonals ? step / 2.0 : step;
        auto columnStep = family == CreaseFamily::Rows ? 0.0 : stepAcross;
        auto rowStep = family == CreaseFamily::Columns ? 0.0 : stepAcross;

        auto before = heightAtSample(column - columnStep, row - rowStep);
        auto after = heightAtSample(column + columnStep, row + rowStep);
        return std::abs(before + after - 2.0 * heightAtSample(column, row)) / step;
    }

    double cutTolerance() const
    {
        constexpr auto metres = 0.002;
        return metres / terrain.spacing();
    }

    float heightAtSample(double column, double row) const
    {
        auto origin = terrain.origin();
        return terrain.heightAt({origin.x + (float) column * terrain.spacing(),
                                 origin.z + (float) row * terrain.spacing()});
    }

    PaintVertex vertexWithNormalUnder(const PaintPiece& piece) const
    {
        auto middleColumn = 0.0;
        auto middleRow = 0.0;

        for (auto& corner: piece)
        {
            middleColumn += corner.column / piece.size();
            middleRow += corner.row / piece.size();
        }

        auto column = std::floor(middleColumn);
        auto row = std::floor(middleRow);
        auto isNearCellOrigin = middleColumn - column + middleRow - row <= 1.0;

        auto rowOfSlopeX = isNearCellOrigin ? row : row + 1.0;
        auto columnOfSlopeZ = isNearCellOrigin ? column : column + 1.0;

        auto riseX = heightAtSample(column + 1.0, rowOfSlopeX)
                     - heightAtSample(column, rowOfSlopeX);
        auto riseZ = heightAtSample(columnOfSlopeZ, row + 1.0)
                     - heightAtSample(columnOfSlopeZ, row);
        auto length = std::hypot(riseX, terrain.spacing(), riseZ);

        return {.normalX = -riseX / length,
                .normalY = terrain.spacing() / length,
                .normalZ = -riseZ / length};
    }

    void addPiece(const StreetFrame& frame, const PaintPiece& piece)
    {
        auto firstVertex = mesh.vertices.size();
        auto numIndicesBefore = mesh.indices.size();
        auto vertex = vertexWithNormalUnder(piece);
        vertex.stroke = (std::uint32_t) mesh.strokes.size();

        for (auto& corner: piece)
        {
            auto world = frame.toWorld(corner.inStroke);
            vertex.x = (float) world.x;
            vertex.z = (float) world.z;
            vertex.y = terrain.heightAt({vertex.x, vertex.z}) + level;
            vertex.along = (float) corner.inStroke.along;
            vertex.across = (float) corner.inStroke.across;
            mesh.vertices.add(vertex);
        }

        for (auto corner = 2; corner < piece.size(); ++corner)
            addTriangle(firstVertex, firstVertex + corner - 1, firstVertex + corner);

        if (mesh.indices.size() == numIndicesBefore)
            mesh.vertices.resize(firstVertex);
    }

    // Slivers that rounding to floats closes or turns over are left out.
    void addTriangle(int first, int second, int third)
    {
        constexpr auto smallestDoubledPaintArea = 1e-8;

        auto& a = mesh.vertices[first];
        auto& b = mesh.vertices[second];
        auto& c = mesh.vertices[third];

        auto doubledArea = ((double) b.z - a.z) * ((double) c.x - a.x)
                           - ((double) b.x - a.x) * ((double) c.z - a.z);

        if (doubledArea <= smallestDoubledPaintArea)
            return;

        for (auto index: {first, second, third})
            mesh.indices.add((std::uint32_t) index);
    }

    RoadMarkingMesh& mesh;
    const World::Terrain& terrain;
    float level = 0.f;
};

class MarkingPainter
{
public:
    MarkingPainter(const World::RoadMarking& markingToPaint,
                   RoadSurvey& surveyToUse,
                   PaintDraper& draperToUse)
        : marking(markingToPaint)
        , survey(surveyToUse)
        , draper(draperToUse)
        , frame(markingToPaint)
        , variety(markingToPaint)
    {
    }

    void paint()
    {
        using enum World::MarkingType;

        switch (marking.type)
        {
            case Crosswalk:
                return addCrosswalk();
            case StopBar:
                return addStopBar();
            case DoubleYellowLine:
                return addDoubleLine();
            case DashedLine:
                return addDashes();
            case GreenBikeLane:
                return addGreenBikeLane();
            case BikeLane:
                return addUnpaintedBikeLane();
            case BusLane:
                return addBusLane();
            case SolidLine:
                return addSolidLine();
            case SharedLane:
                return addBikes(widestBike, PaintSymbol::BikeAndChevrons);
        }
    }

private:
    static constexpr auto widestBike = 1.17;

    void add(const StrokeShape& shape, PaintKind paintKind)
    {
        draper.addStroke(frame, shape, paintKind, variety);
    }

    void addFullLength(double across, double width, PaintKind paintKind)
    {
        add({{0.0, across}, marking.length, width}, paintKind);
    }

    void addCrosswalk()
    {
        CrosswalkFitter {marking, survey}.forEachBar(
            [&](const StrokeShape& bar) { add(bar, PaintKind::White); });
    }

    void addStopBar()
    {
        if (auto bar = fittedStopBar(marking, survey))
            add(*bar, PaintKind::White);
    }

    void addDoubleLine()
    {
        constexpr auto lineWidth = 0.123;

        for (auto across: {-lineWidth, lineWidth})
            addFullLength(across, lineWidth, PaintKind::Yellow);
    }

    void addDashes()
    {
        constexpr auto dashSpacing = 10.4;
        constexpr auto longestDash = 3.04;
        constexpr auto largestPaintedShare = 0.55;

        auto numDashes = std::max(1, (int) std::round(marking.length / dashSpacing));
        auto share = (double) marking.length / numDashes;
        auto dashLength = std::min(longestDash, share * largestPaintedShare);

        for (auto dash = 0; dash < numDashes; ++dash)
        {
            auto along = (dash + 0.5) * share - marking.length / 2.0;
            add({{along, 0.0}, dashLength, marking.width}, PaintKind::White);
        }
    }

    void addRails()
    {
        constexpr auto railWidth = 0.125;
        constexpr auto railInset = 0.065;

        auto across = marking.width / 2.0 - railInset;

        for (auto side: {-1.0, 1.0})
            addFullLength(side * across, railWidth, PaintKind::White);
    }

    void addGreenBikeLane()
    {
        constexpr auto unpaintedWidth = 0.238;
        constexpr auto narrowestFill = 0.04;

        addFullLength(0.0,
                      std::max(narrowestFill, marking.width - unpaintedWidth),
                      PaintKind::Green);
        addUnpaintedBikeLane();
    }

    void addUnpaintedBikeLane()
    {
        constexpr auto clearOfRails = 0.352;
        constexpr auto narrowestBike = 0.84;

        addRails();
        addBikes(std::clamp(marking.width - clearOfRails, narrowestBike, widestBike),
                 PaintSymbol::BikeAndArrow);
    }

    void addBikes(double width, PaintSymbol symbol)
    {
        constexpr auto shortestLane = 8.0;
        constexpr auto bikeLength = 2.61;

        addSymbols({{}, bikeLength, width, symbol}, shortestLane);
    }

    void addBusLane()
    {
        constexpr auto shortestLane = 13.0;

        addFullLength(0.0, marking.width, PaintKind::Red);
        addRails();
        addSymbols({{}, 5.28, 2.17, PaintSymbol::BusOnly}, shortestLane);
    }

    void addSymbols(StrokeShape shape, double shortestLane)
    {
        constexpr auto lengthPerSymbol = 32.0;

        if (marking.length < shortestLane)
            return;

        auto numSymbols = std::max(1, (int) (marking.length / lengthPerSymbol));
        auto share = (double) marking.length / numSymbols;

        for (auto symbol = 0; symbol < numSymbols; ++symbol)
        {
            shape.centre.along = (symbol + 0.5) * share - marking.length / 2.0;
            add(shape, PaintKind::White);
        }
    }

    void addSolidLine()
    {
        addFullLength(0.0,
                      marking.width,
                      marking.isYellow ? PaintKind::Yellow : PaintKind::White);
    }

    const World::RoadMarking& marking;
    RoadSurvey& survey;
    PaintDraper& draper;
    StreetFrame frame;
    PaintVariety variety;
};
} // namespace

SrgbColour colourOf(PaintKind paint)
{
    switch (paint)
    {
        case PaintKind::White:
            return {0xe0, 0xe0, 0xd9};
        case PaintKind::Yellow:
            return {0xf4, 0xb1, 0x2a};
        case PaintKind::Green:
            return {0x63, 0xa4, 0x8f};
        case PaintKind::Red:
            return {0xa7, 0x57, 0x50};
    }

    return {};
}

bool isFill(PaintKind paint)
{
    return paint == PaintKind::Green || paint == PaintKind::Red;
}

float paintLevel()
{
    return groundLevelOf((int) World::Surface::Asphalt) + paintHeightAboveRoad;
}

RoadMarkingMesh roadMarkingMeshOf(const World::Tile& tile,
                                  const World::Terrain& terrain,
                                  const eacp::Vector<const World::Tile*>& neighbours)
{
    auto mesh = RoadMarkingMesh {};

    if (tile.roadMarkings.empty())
        return mesh;

    auto survey = RoadSurvey {tile, neighbours};
    auto draper = PaintDraper {mesh, terrain};

    for (auto& marking: tile.roadMarkings)
        MarkingPainter {marking, survey, draper}.paint();

    return mesh;
}

void addPaintedRectangle(RoadMarkingMesh& mesh,
                         const PaintedRectangle& rectangle,
                         const World::Terrain& terrain)
{
    auto marking = World::RoadMarking {};
    marking.type = World::MarkingType::SolidLine;
    marking.centre = rectangle.centre;
    marking.yaw = rectangle.yaw;

    auto numStrokesBefore = mesh.strokes.size();
    auto variety = PaintVariety {marking};

    PaintDraper {mesh, terrain, rectangle.level}.addStroke(
        StreetFrame {marking},
        {.length = rectangle.length, .width = rectangle.width},
        PaintKind::White,
        variety);

    for (auto index = numStrokesBefore; index < mesh.strokes.size(); ++index)
    {
        mesh.strokes[index].tone = 1.f;
        mesh.strokes[index].colour = rectangle.colour;
    }
}

eacp::Vector<WholeCrosswalk>
    wholeCrosswalksOf(const World::Tile& tile,
                      const eacp::Vector<const World::Tile*>& neighbours)
{
    auto crosswalks = eacp::Vector<WholeCrosswalk> {};

    if (tile.roadMarkings.empty())
        return crosswalks;

    auto survey = RoadSurvey {tile, neighbours};

    for (auto index = 0; index < tile.roadMarkings.size(); ++index)
    {
        auto& marking = tile.roadMarkings[index];

        if (marking.type != World::MarkingType::Crosswalk)
            continue;

        if (auto bars = CrosswalkFitter {marking, survey}.forEachBar(
                [](const StrokeShape&) {}))
            crosswalks.add({index, bars->lowest, bars->highest});
    }

    return crosswalks;
}
} // namespace blendiny::Shapes
