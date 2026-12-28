#include "Crossings.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <utility>

namespace blendiny::Traffic
{
namespace
{
// Two of the widest vehicles touch when their middles are this close.
constexpr auto touchingDistance = 2.2;

// A vehicle that leaves the city still sticks out this far past its last road.
constexpr auto overhangAtLastEnd = 3.65;

// No vehicle appears with its rear nearer to the start of a chain of roads.
constexpr auto emptyMetresAtFirstStart = 12.0;

// Roads side by side for longer do not cross: the city's data puts the two
// carriageways of some highways on top of each other.
constexpr auto longestCrossing = 45.0;

constexpr auto acceptedLineError = 0.5;
constexpr auto lineMargin = 1.0;

// Vehicles give a junction up this far before their rear has left it.
constexpr auto clearMargin = 0.86;
constexpr auto farthestLineMove = 15.0;

// Too little space to wait between a junction and a crossing after it.
constexpr auto longestGapWithoutLine = 13.5;

constexpr auto maxRoadsAround = 6;
constexpr auto linkTolerance = 0.05;

// Metres along a road or a chain of them.
struct Span
{
    bool isEmpty() const { return last < first; }
    double length() const { return last - first; }

    void include(Span other)
    {
        first = std::min(first, other.first);
        last = std::max(last, other.last);
    }

    double first = 0.0;
    double last = -1.0;
};

using RoadPair = std::pair<RoadIndex, RoadIndex>;

// Where each of two roads is too close to the other.
struct Meeting
{
    Span onFirst;
    Span onSecond;
};

using Meetings = std::map<RoadPair, Meeting>;

// Metres from the road's start. Can go on over the roads after it.
struct Stretch
{
    RoadIndex road = 0;
    Span span;
};

struct Piece
{
    World::PointXZ end() const
    {
        return {(float) (leg->start.x + leg->direction.x * length),
                (float) (leg->start.z + leg->direction.z * length)};
    }

    RoadIndex road = 0;
    const Leg* leg = nullptr;
    double length = 0.0;

    // Pieces that touch have boxes that overlap.
    float minX = 0.f;
    float maxX = 0.f;
    float minZ = 0.f;
    float maxZ = 0.f;
};

// By their least z.
eacp::Vector<Piece> piecesOf(const eacp::Vector<Road>& roads)
{
    auto pieces = eacp::Vector<Piece> {};

    for (auto index = 0; index < roads.size(); ++index)
    {
        auto& road = roads[index];

        for (auto& leg: road.legs)
        {
            auto isLastEnd = !road.successor && &leg == &road.legs.back();
            auto piece = Piece {.road = index, .leg = &leg, .length = leg.length};
            piece.length += isLastEnd ? overhangAtLastEnd : 0.0;

            constexpr auto margin = (float) touchingDistance * 0.5f;
            auto end = piece.end();
            piece.minX = std::min(leg.start.x, end.x) - margin;
            piece.maxX = std::max(leg.start.x, end.x) + margin;
            piece.minZ = std::min(leg.start.z, end.z) - margin;
            piece.maxZ = std::max(leg.start.z, end.z) + margin;
            pieces.add(piece);
        }
    }

    std::ranges::sort(pieces, std::less {}, &Piece::minZ);
    return pieces;
}

// Where the piece is within touching distance of a point.
Span spanNear(const Piece& piece, World::PointXZ point)
{
    auto& [start, direction, length, distance] = *piece.leg;
    auto dx = (double) point.x - start.x;
    auto dz = (double) point.z - start.z;
    auto along = dx * direction.x + dz * direction.z;
    auto across = dx * direction.z - dz * direction.x;
    auto square = touchingDistance * touchingDistance - across * across;

    if (square < 0.0)
        return {};

    auto half = std::sqrt(square);
    return {std::max(0.0, along - half), std::min(piece.length, along + half)};
}

// Where it is that close to the other piece, between that one's two ends.
Span spanBeside(const Piece& piece, const Piece& other)
{
    auto span = Span {0.0, piece.length};
    auto dx = (double) piece.leg->start.x - other.leg->start.x;
    auto dz = (double) piece.leg->start.z - other.leg->start.z;
    auto own = piece.leg->direction;
    auto theirs = other.leg->direction;

    // Keeps the part where `value + slope * distance` lies in the range.
    auto clip = [&](double value, double slope, double least, double most)
    {
        if (std::abs(slope) < 1.0e-9)
        {
            if (value < least || value > most)
                span = {};

            return;
        }

        auto ends = std::minmax({(least - value) / slope, (most - value) / slope});
        span = {std::max(span.first, ends.first), std::min(span.last, ends.second)};
    };

    clip(dx * theirs.x + dz * theirs.z,
         (double) own.x * theirs.x + (double) own.z * theirs.z,
         0.0,
         other.length);
    clip(dx * theirs.z - dz * theirs.x,
         (double) own.x * theirs.z - (double) own.z * theirs.x,
         -touchingDistance,
         touchingDistance);
    return span;
}

// From the start of the piece's road.
Span spanTooClose(const Piece& piece, const Piece& other)
{
    auto result = Span {std::numeric_limits<double>::infinity(),
                        -std::numeric_limits<double>::infinity()};

    for (auto part: {spanBeside(piece, other),
                     spanNear(piece, other.leg->start),
                     spanNear(piece, other.end())})
        if (!part.isEmpty())
            result.include(part);

    result.first += piece.leg->distance;
    result.last += piece.leg->distance;
    return result;
}

bool areLinked(const eacp::Vector<Road>& roads, RoadIndex a, RoadIndex b)
{
    auto leadsTo = [&](RoadIndex from, RoadIndex to)
    {
        auto next = roads[from].successor;
        return next && !roads[from].joinsSuccessor
               && (*next == to || roads[*next].twin == to
                   || roads[*next].startsBeside == to);
    };

    // Vehicles look for a gap where roads merge.
    auto mergeTargetOf = [&](RoadIndex road)
    { return roads[road].mergeStart ? *roads[road].successor : road; };

    return a == b || leadsTo(a, b) || leadsTo(b, a) || roads[a].twin == b
           || roads[a].startsBeside == b || mergeTargetOf(a) == mergeTargetOf(b);
}

void addMeeting(Meetings& meetings, const Piece& a, const Piece& b)
{
    if (a.road > b.road)
        return addMeeting(meetings, b, a);

    auto onA = spanTooClose(a, b);
    auto onB = spanTooClose(b, a);

    if (onA.isEmpty() || onB.isEmpty())
        return;

    auto [found, isNew] = meetings.try_emplace({a.road, b.road}, Meeting {onA, onB});

    if (!isNew)
    {
        found->second.onFirst.include(onA);
        found->second.onSecond.include(onB);
    }
}

Meetings findMeetings(const eacp::Vector<Road>& roads)
{
    auto pieces = piecesOf(roads);
    auto meetings = Meetings {};

    for (auto a = pieces.begin(); a != pieces.end(); ++a)
        for (auto b = a + 1; b != pieces.end() && b->minZ <= a->maxZ; ++b)
            if (b->minX <= a->maxX && a->minX <= b->maxX
                && !areLinked(roads, a->road, b->road))
                addMeeting(meetings, *a, *b);

    return meetings;
}

// Joins the meetings of roads that follow each other into whole crossings.
class CrossingFinder
{
public:
    struct Crossing
    {
        Stretch a;
        Stretch b;
    };

    CrossingFinder(const eacp::Vector<Road>& roadsToUse, Meetings meetingsToJoin)
        : roads(roadsToUse)
        , meetings(std::move(meetingsToJoin))
    {
    }

    eacp::Vector<Crossing> find()
    {
        auto crossings = eacp::Vector<Crossing> {};

        while (!meetings.empty())
        {
            onA.clear();
            onB.clear();
            auto [a, b] = meetings.begin()->first;
            collect(a, b);
            crossings.add({stretchOver(onA), stretchOver(onB)});
        }

        return crossings;
    }

private:
    using Spans = std::map<RoadIndex, Span>;

    static void include(Spans& spans, RoadIndex road, Span span)
    {
        auto [found, isNew] = spans.try_emplace(road, span);

        if (!isNew)
            found->second.include(span);
    }

    void collect(RoadIndex a, RoadIndex b)
    {
        auto found = meetings.find(std::minmax(a, b));

        if (found == meetings.end())
            return;

        auto [spanA, spanB] = found->second;

        if (a > b)
            std::swap(spanA, spanB);

        meetings.erase(found);
        include(onA, a, spanA);
        include(onB, b, spanB);

        for (auto nextA: reachedFrom(a, spanA))
            for (auto nextB: reachedFrom(b, spanB))
                collect(nextA, nextB);
    }

    // The road, and those that the span touches at its ends.
    eacp::Vector<RoadIndex> reachedFrom(RoadIndex index, Span span) const
    {
        auto& road = roads[index];
        auto reached = eacp::Vector<RoadIndex> {index};

        if (road.successor && !road.joinsSuccessor
            && span.last > road.length - linkTolerance)
            reached.add(*road.successor);

        if (!road.predecessors.empty() && span.first < linkTolerance)
            reached.add(road.predecessors.front());

        return reached;
    }

    Stretch stretchOver(const Spans& spans) const
    {
        auto isFirst = [&](const auto& entry)
        {
            auto& before = roads[entry.first].predecessors;
            return before.empty() || !spans.contains(before.front());
        };

        auto found = std::ranges::find_if(spans, isFirst);
        auto [first, span] = found == spans.end() ? *spans.begin() : *found;
        auto start = roads[first].length;
        auto next = roads[first].successor;

        auto last = first;

        while (next && *next != first && !roads[last].joinsSuccessor
               && spans.contains(*next))
        {
            last = *next;
            span.last = start + spans.at(*next).last;
            start += roads[*next].length;
            next = roads[*next].successor;
        }

        return {first, span};
    }

    const eacp::Vector<Road>& roads;
    Meetings meetings;
    Spans onA;
    Spans onB;
};

// Finds or makes the junctions that a crossing's vehicles wait before.
class CrossingGuard
{
public:
    explicit CrossingGuard(eacp::Vector<Road>& roadsToChange)
        : roads(roadsToChange)
    {
        for (auto& road: roads)
            lastNewNode = std::min(lastNewNode, road.node.value_or(0));
    }

    // Whichever way the vehicles reach each stretch.
    void separateAllWays(const Stretch& a, const Stretch& b)
    {
        for (auto& wayToA: waysTo(a))
            for (auto& wayToB: waysTo(b))
                separate(wayToA, wayToB);
    }

private:
    // The stretch, and the same measured from each road that joins shortly before it.
    eacp::Vector<Stretch> waysTo(const Stretch& stretch) const
    {
        auto ways = eacp::Vector<Stretch> {stretch};
        auto index = stretch.road;
        auto start = 0.0;

        while (stretch.span.last - start < longestCrossing)
        {
            for (auto joining: roads[index].joiningRoads)
            {
                auto& road = roads[joining];
                auto joinedAt = start + road.entryDistance;

                if (joinedAt < stretch.span.last
                    && stretch.span.last - joinedAt < longestCrossing)
                    ways.add({joining,
                              {stretch.span.first - joinedAt + road.length,
                               stretch.span.last - joinedAt + road.length}});
            }

            auto& before = roads[index].predecessors;

            if (before.empty() || roads[before.front()].node)
                break;

            index = before.front();
            start -= roads[index].length;
        }

        return ways;
    }

    void separate(const Stretch& a, const Stretch& b)
    {
        if (isNeverReached(a) || isNeverReached(b) || shareJunction(a, b)
            || std::max(a.span.length(), b.span.length()) > longestCrossing)
            return;

        auto entryA = findEntry(a);
        auto entryB = findEntry(b);

        if (!entryA || !entryB || entryA->road == entryB->road)
            return;

        apply(*entryA);
        apply(*entryB);
        addConflict(entryA->road, entryB->road);
        addConflict(entryB->road, entryA->road);
    }

    // A road with, or for, a junction. The span goes from the stop line to where the
    // junction ends, from the start of the stretch's road.
    struct Entry
    {
        RoadIndex road = 0;
        double roadStart = 0.0;
        Span span;
    };

    bool isNeverReached(const Stretch& stretch) const
    {
        return roads[stretch.road].predecessors.empty()
               && stretch.span.last < emptyMetresAtFirstStart;
    }

    Entry entryAt(RoadIndex index, double roadStart) const
    {
        auto& road = roads[index];
        auto end = roadStart + road.length;
        return {
            index, roadStart, {end - road.stopDistance, end + road.clearDistance}};
    }

    // In both directions, the road itself first.
    eacp::Vector<Entry> entriesAround(const Stretch& stretch) const
    {
        auto entries = eacp::Vector<Entry> {};
        auto start = 0.0;
        auto road = std::optional {stretch.road};

        for (auto count = 0; road && count < maxRoadsAround; ++count)
        {
            if (roads[*road].node)
                entries.add(entryAt(*road, start));

            start += roads[*road].metresToSuccessor();
            road = roads[*road].successor;
        }

        start = 0.0;
        auto* before = &roads[stretch.road].predecessors;

        for (auto count = 0; !before->empty() && count < maxRoadsAround; ++count)
        {
            auto previous = before->front();
            start -= roads[previous].length;

            if (roads[previous].node)
                entries.add(entryAt(previous, start));

            before = &roads[previous].predecessors;
        }

        return entries;
    }

    static Entry extended(Entry entry, Span wanted)
    {
        entry.span.include(wanted);
        return entry;
    }

    static bool covers(const Entry& entry, const Stretch& stretch)
    {
        return entry.span.first <= stretch.span.first + acceptedLineError
               && entry.span.last >= stretch.span.last + clearMargin;
    }

    bool shareJunction(const Stretch& a, const Stretch& b) const
    {
        auto entriesOfB = entriesAround(b);

        for (auto& entry: entriesAround(a))
        {
            auto isSameJunction = [&](const Entry& other)
            {
                return covers(other, b)
                       && roads[other.road].node == roads[entry.road].node;
            };

            if (covers(entry, a) && std::ranges::any_of(entriesOfB, isSameJunction))
                return true;
        }

        return false;
    }

    std::optional<Entry> findEntry(const Stretch& stretch) const
    {
        auto wanted = stretch.span;
        wanted.first -= lineMargin;
        wanted.last += clearMargin;

        if (auto near = nearestEntry(stretch, wanted))
            return near;

        return newEntry(stretch, wanted);
    }

    // One that covers the stretch once it is made a little longer.
    std::optional<Entry> nearestEntry(const Stretch& stretch, Span wanted) const
    {
        auto nearest = std::optional<Entry> {};
        auto nearestChange = 0.0;

        for (auto& entry: entriesAround(stretch))
        {
            auto lineMove = std::max(0.0, entry.span.first - wanted.first);
            auto gap = std::max(0.0, wanted.first - entry.span.last);
            auto isOnRoad = entry.span.first - lineMove >= entry.roadStart;

            if (lineMove > farthestLineMove || gap > longestGapWithoutLine
                || !isOnRoad)
                continue;

            if (!nearest || lineMove + gap < nearestChange)
            {
                nearest = extended(entry, wanted);
                nearestChange = lineMove + gap;
            }
        }

        return nearest;
    }

    std::optional<Entry> newEntry(const Stretch& stretch, Span wanted) const
    {
        auto start = 0.0;
        auto road = stretch.road;

        if (roads[road].joinsSuccessor && roads[road].node
            && wanted.first > roads[road].length)
            return extended(entryAt(road, start), wanted);

        while (wanted.first < start || roads[road].node)
        {
            auto& before = roads[road].predecessors;

            if (before.empty())
                return {};

            road = before.front();
            wanted.first = std::min(wanted.first, start);
            start -= roads[road].length;

            if (stretch.span.last - wanted.first > longestCrossing)
                return {};

            if (roads[road].node)
                return extended(entryAt(road, start), wanted);
        }

        return Entry {road, start, wanted};
    }

    void apply(const Entry& entry)
    {
        auto& road = roads[entry.road];
        auto end = entry.roadStart + road.length;
        road.stopDistance = std::max(0.0, end - entry.span.first);
        road.clearDistance = entry.span.last - end;

        if (!road.node)
            road.node = lastNewNode -= 1;
    }

    void addConflict(RoadIndex road, RoadIndex other)
    {
        auto& conflicts = roads[road].conflicts;

        if (std::ranges::find(conflicts, other) == conflicts.end())
            conflicts.add(other);
    }

    eacp::Vector<Road>& roads;

    // Below zero, unlike those of the city's data.
    int lastNewNode = 0;
};
} // namespace

void separateCrossingRoads(eacp::Vector<Road>& roads)
{
    auto guard = CrossingGuard {roads};

    for (auto& [a, b]: CrossingFinder {roads, findMeetings(roads)}.find())
        guard.separateAllWays(a, b);
}
} // namespace blendiny::Traffic
