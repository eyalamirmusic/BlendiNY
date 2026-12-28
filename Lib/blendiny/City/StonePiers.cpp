#include "StonePiers.h"

#include <blendiny/Render/Facade.h>
#include <blendiny/Shapes/Rings.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace blendiny::City
{
namespace
{
using Landmarks::Solid;
using Shapes::SrgbColour;
using World::PointXZ;

// The sizes, the order and the colours are from districts/rockefeller.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto pierLimestone = SrgbColour {0xc8, 0xbc, 0xa8};
constexpr auto palePierLimestone = SrgbColour {0xda, 0xd0, 0xbf};

struct PierSize
{
    float width = 0.f;

    // Metres out from the wall.
    float front = 0.f;
};

constexpr auto thinPier = PierSize {0.306f, 0.2195f};
constexpr auto strongPier = PierSize {0.524f, 0.278f};
constexpr auto baysPerStrongPier = 5;

constexpr auto courseHeight = 0.428f;
constexpr auto courseBelowTop = 0.029f;
constexpr auto courseFront = 0.3f;

constexpr auto depthInsideWall = 0.05f;

// From the end of a piece of stone to where it is looked at, clear of what stands
// right beside it.
constexpr auto placeMargin = 0.05f;

// Piers start this far below a roof and stop this far below the top of their wall,
// so that those of stacked parts meet.
constexpr auto pierJoint = 0.05f;

struct HeightSpan
{
    float height() const { return top - bottom; }

    float bottom = 0.f;
    float top = 0.f;
};

// A wall as far up as its bays stay the same, over all the parts that share it.
struct PieredWall
{
    bool isAlong(const PieredWall& other) const
    {
        constexpr auto samePlace = 0.03f;

        auto areClose = [](PointXZ a, PointXZ b)
        { return std::hypot(a.x - b.x, a.z - b.z) < samePlace; };

        return areClose(from, other.from) && areClose(to, other.to);
    }

    bool standsOn(const PieredWall& lower) const
    {
        constexpr auto sameHeight = 0.02f;

        return isAlong(lower)
               && std::abs(heights.bottom - lower.heights.top) < sameHeight;
    }

    float width() const { return std::hypot(to.x - from.x, to.z - from.z); }
    float bayWidth() const { return width() / (float) numBays; }

    Landmarks::Frame axis() const
    {
        return {from, std::atan2(from.z - to.z, to.x - from.x)};
    }

    PointXZ from;
    PointXZ to;
    int numBays = 0;
    HeightSpan heights;
    bool startsOverGroundStorey = false;
};

bool isWithin(const Shapes::Prism& prism, PointXZ point)
{
    auto holds = [&](const World::Ring& ring)
    { return Shapes::isInside(ring, point); };

    return holds(prism.outline) && std::ranges::none_of(prism.holes, holds);
}

struct StoneMason
{
    explicit StoneMason(const PieredBuilding& buildingToUse)
        : building(buildingToUse)
    {
        for (auto index = 0; index < (int) building.walls.size(); ++index)
            addWall(index);
    }

    int partOf(int wall) const
    {
        return (int) (building.walls[(std::size_t) wall].part
                      - building.walls.front().part);
    }

    // The small sheds on the roofs have plain walls.
    bool isLargePart(int part) const
    {
        constexpr auto leastWidth = 10.f;

        for (auto index = 0; index < (int) building.walls.size(); ++index)
            if (partOf(index) == part
                && building.walls[(std::size_t) index].width > leastWidth)
                return true;

        return false;
    }

    void addWall(int index)
    {
        auto& record = building.records[(std::size_t) index];
        auto part = partOf(index);

        if (record.frontage == Shapes::Frontage::partyWall || !isLargePart(part))
            return;

        auto isOpenSide = record.frontage == Shapes::Frontage::openSide;
        auto bayWidth = Render::bayWidthOf(record.width, isOpenSide, building.look);

        auto& start = building.corners[(std::size_t) index * 4];
        auto& end = building.corners[(std::size_t) index * 4 + 1];
        auto hasGroundStorey = record.firstStorey > 0.f;

        auto wall = PieredWall {};
        wall.from = {start.x, start.z};
        wall.to = {end.x, end.z};
        wall.numBays = (int) std::lround(record.width / bayWidth);
        wall.heights = {hasGroundStorey ? record.floorY + record.firstStorey
                                        : building.prisms[part].bottom,
                        building.prisms[part].top};
        wall.startsOverGroundStorey = hasGroundStorey;

        if (wall.numBays < 2 || wall.heights.height() <= 0.f)
            return;

        for (auto& lower: walls)
            if (wall.standsOn(lower) && wall.numBays == lower.numBays)
            {
                lower.heights.top = wall.heights.top;
                return;
            }

        walls.add(wall);
    }

    // With the walls straight above and below it.
    float heightOfStack(const PieredWall& wall) const
    {
        auto lowest = &wall;
        auto highest = &wall;

        for (auto& other: walls)
            if (other.standsOn(*highest))
                highest = &other;

        for (auto index = walls.size() - 1; index >= 0; --index)
            if (lowest->standsOn(walls[index]))
                lowest = &walls[index];

        return highest->heights.top - lowest->heights.bottom;
    }

    // The heights at which no other part of the building is in the way at any of
    // these places along the wall, from the wall out to `front`.
    eacp::Vector<HeightSpan> visibleSpans(const PieredWall& wall,
                                          std::initializer_list<float> places,
                                          float front) const
    {
        auto axis = wall.axis();
        auto points = eacp::Vector<PointXZ> {};

        for (auto across: places)
            for (auto outwards: {front * 0.5f, front})
                points.add(axis.toWorld({across, outwards}));

        auto hidden = eacp::Vector<HeightSpan> {};

        for (auto& prism: building.prisms)
            if (std::ranges::any_of(
                    points, [&](PointXZ point) { return isWithin(prism, point); }))
                hidden.add({prism.bottom, prism.top});

        std::ranges::sort(hidden, {}, &HeightSpan::bottom);

        auto visible = eacp::Vector<HeightSpan> {};
        auto bottom = wall.heights.bottom;

        for (auto& span: hidden)
        {
            if (span.bottom > bottom)
                visible.add({bottom, std::min(span.bottom, wall.heights.top)});

            bottom = std::max(bottom, span.top);

            if (bottom >= wall.heights.top)
                return visible;
        }

        visible.add({bottom, wall.heights.top});
        return visible;
    }

    static Solid blockOf(float left,
                         float right,
                         const HeightSpan& heights,
                         float front,
                         SrgbColour colour)
    {
        return {Landmarks::Slab {.outline = {{left, heights.bottom},
                                             {right, heights.bottom},
                                             {right, heights.top},
                                             {left, heights.top}},
                                 .back = -depthInsideWall,
                                 .front = front},
                colour};
    }

    void addPier(eacp::Vector<Solid>& piers, const PieredWall& wall, int index) const
    {
        constexpr auto shortestPier = 1.f;

        // Narrower than the stone beside a window, as an end has only one side.
        constexpr auto widestShareOfBay = 0.2f;

        auto isAtEnd = index == 0 || index == wall.numBays;
        auto isFifth = index % baysPerStrongPier == 0 && index < wall.numBays - 1;
        auto& size = isAtEnd || isFifth ? strongPier : thinPier;
        auto colour = index % 3 == 0 ? palePierLimestone : pierLimestone;

        auto width = std::min(size.width, wall.bayWidth() * widestShareOfBay);
        auto middle = std::clamp((float) index * wall.bayWidth(),
                                 width * 0.5f,
                                 wall.width() - width * 0.5f);
        auto left = middle - width * 0.5f;
        auto right = middle + width * 0.5f;

        for (auto span:
             visibleSpans(wall,
                          {left + placeMargin, middle, right - placeMargin},
                          size.front))
        {
            if (span.height() < shortestPier)
                continue;

            auto startsAtFoot = span.bottom == wall.heights.bottom;

            if (!startsAtFoot || !wall.startsOverGroundStorey)
                span.bottom -= pierJoint;

            if (span.top == wall.heights.top)
                span.top -= pierJoint;

            piers.add(blockOf(left, right, span, size.front, colour));
        }
    }

    bool isBayVisible(const PieredWall& wall, int bay, float height) const
    {
        auto isVisibleAt = [&](float across)
        {
            return std::ranges::any_of(
                visibleSpans(wall, {across}, courseFront),
                [&](const HeightSpan& span)
                { return span.bottom <= height && height <= span.top; });
        };

        auto left = (float) bay * wall.bayWidth();
        auto right = left + wall.bayWidth();

        return isVisibleAt(left + placeMargin) || isVisibleAt((left + right) * 0.5f)
               || isVisibleAt(right - placeMargin);
    }

    // `seenAt` is a height of the wall that decides which bays have the course.
    void addCourse(eacp::Vector<Solid>& courses,
                   const PieredWall& wall,
                   float top,
                   float seenAt) const
    {
        auto heights = HeightSpan {top - courseHeight, top};

        for (auto bay = 0; bay < wall.numBays; ++bay)
        {
            auto first = bay;

            while (bay < wall.numBays && isBayVisible(wall, bay, seenAt))
                ++bay;

            if (bay == first)
                continue;

            auto left = (float) first * wall.bayWidth();
            auto right = (float) bay * wall.bayWidth();

            // Round the corners of the building.
            if (first == 0)
                left -= courseFront;

            if (bay == wall.numBays)
                right += courseFront;

            courses.add(
                blockOf(left, right, heights, courseFront, palePierLimestone));
        }
    }

    // Whether a pier's foot would stand out over what is below the wall.
    bool needsFooting(const PieredWall& wall) const
    {
        auto continues = [&](const PieredWall& lower)
        { return wall.standsOn(lower); };

        if (std::ranges::any_of(walls, continues))
            return false;

        auto axis = wall.axis();
        auto bottom = wall.heights.bottom;

        for (auto index = 0; index <= wall.numBays; ++index)
        {
            auto foot = axis.toWorld({(float) index * wall.bayWidth(), courseFront});

            auto isUnderFoot = [&](const Shapes::Prism& prism)
            {
                return prism.bottom < bottom && prism.top > bottom - pierJoint
                       && isWithin(prism, foot);
            };

            if (std::ranges::none_of(building.prisms, isUnderFoot))
                return true;
        }

        return false;
    }

    eacp::Vector<WallStone> stone() const
    {
        constexpr auto lowestStack = 4.f;

        auto stone = eacp::Vector<WallStone> {};

        for (auto& wall: walls)
        {
            if (heightOfStack(wall) < lowestStack)
                continue;

            auto& [axis, piers, courses] = stone.create();
            axis = wall.axis();

            for (auto index = 0; index <= wall.numBays; ++index)
                addPier(piers, wall, index);

            auto [bottom, top] = wall.heights;
            addCourse(courses, wall, top - courseBelowTop, top - courseHeight);

            if (needsFooting(wall))
                addCourse(courses, wall, bottom, bottom);
        }

        return stone;
    }

    const PieredBuilding& building;
    eacp::Vector<PieredWall> walls;
};
} // namespace

bool hasStonePiers(int bin)
{
    constexpr auto thirtyRockefellerPlaza = 1076262;
    constexpr auto internationalBuilding = 1083860;

    return bin == thirtyRockefellerPlaza || bin == internationalBuilding;
}

eacp::Vector<WallStone> wallStoneOf(const PieredBuilding& building)
{
    if (building.walls.empty())
        return {};

    return StoneMason {building}.stone();
}
} // namespace blendiny::City
