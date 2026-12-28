#pragma once

#include <blendiny/World/SidewalkSection.h>

#include <array>
#include <cstdint>
#include <map>

namespace blendiny::Pedestrians
{
// One straight piece of a route, in metres.
struct RouteLeg
{
    // From the route's start. The city's data rounds its legs to whole decimetres.
    double startDistance = 0.0;
    double endDistance = 0.0;

    World::PointXZ start;

    // Of length 1.
    World::PointXZ direction;

    // The leg's true length over its rounded one.
    double stretch = 1.0;
};

// What never changes about one walker.
struct WalkerIdentity
{
    // As in PedestrianAppearance.
    std::uint32_t id = 0;

    // The second stream of a loop walks it backwards.
    int stream = 0;

    // Metres along the stream when the clock is 0.
    double phase = 0.0;

    // Radians by which the walker's swaying is ahead of others'.
    double delay = 0.0;

    // From 0 to below 1. The walker is out while the share of people who are out is
    // at least this.
    double ticket = 0.0;
};

// Metres and seconds.
struct SidewalkRoute
{
    int numStreams() const { return isLoop && !isOneWay ? 2 : 1; }
    int numWalkers() const { return numStreams() * walkersPerStream; }

    // One round of a stream: there and back unless the route is a loop.
    double streamLength() const { return isLoop ? length : 2.0 * length; }

    // `walker` is below numWalkers().
    WalkerIdentity identityOf(int walker) const;

    // Grows the box around the legs.
    void include(World::PointXZ point);

    // Sets everything that follows from the id, the length and `spacing`, the metres
    // between two walkers of a stream.
    void populate(double spacing);

    // Shared by the World::SidewalkSections that the route was made from.
    int id = 0;

    // One way.
    double length = 0.0;
    bool isLoop = false;

    // Of a loop: it has one stream, which walks along its legs and not beside them.
    bool isOneWay = false;

    // In the order of their distance. Some routes have holes between them, or stop
    // short of their length.
    eacp::Vector<RouteLeg> legs;

    std::uint32_t seed = 0;
    int walkersPerStream = 0;

    // Between two walkers of a stream, on average.
    double gap = 0.0;

    // One per stream.
    std::array<double, 2> speeds {};

    // The corners of a box around all the legs.
    World::PointXZ lowest;
    World::PointXZ highest;
};

// The sections of one route by the decimetre where they start.
using RouteSections = std::map<int, const World::SidewalkSection*>;

// At least one section.
SidewalkRoute joinSections(const RouteSections& sections);
} // namespace blendiny::Pedestrians
