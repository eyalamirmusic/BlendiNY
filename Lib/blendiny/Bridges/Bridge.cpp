#include "Bridge.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace blendiny::Bridges
{
namespace
{
// From districts/bridges.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
constexpr auto nearRampLength = 115.f;
constexpr auto farRampLength = 130.f;

constexpr auto pieceLength = 300.f;

float nearestOf(const eacp::Vector<float>& stations, float wanted)
{
    return *std::ranges::min_element(
        stations, {}, [&](float station) { return std::abs(station - wanted); });
}
} // namespace

BridgePoint Footprint::placeAt(float along, float across) const
{
    auto ahead = along * length;
    auto aside = across * width;

    return {offset + ahead * std::sin(heading) + aside * std::cos(heading),
            station + ahead * std::cos(heading) - aside * std::sin(heading)};
}

Vec3 Bridge::at(float offset, float height, float station) const
{
    return {offset, height, middle - station};
}

World::PointXZ Bridge::worldAt(float offset, float station) const
{
    return frame.toWorld({offset, middle - station});
}

float Bridge::separationAt(float station) const
{
    return std::clamp(std::min((station - road.start()) / nearRampLength,
                               (road.end() - station) / farRampLength),
                      0.f,
                      1.f);
}

float Bridge::upperRoadAt(float station) const
{
    return road.heightAt(station) + upperDeckRise * separationAt(station);
}

void Bridge::add(float station, Solid solid)
{
    pieceAt(station).solids.add(std::move(solid));
}

void Bridge::addBar(const ThinBar& bar)
{
    pieceAt(middle - (bar.from.z + bar.to.z) * 0.5f).bars.add(bar);
}

Bridge::Piece& Bridge::pieceAt(float station)
{
    auto isBefore = [&](const Piece& piece) { return piece.end < station; };
    auto piece = std::ranges::find_if_not(pieces, isBefore);

    if (piece == pieces.end())
        --piece;

    return *piece;
}

void Bridge::cutIntoPieces()
{
    auto stations = deckStations();
    auto stretches = eacp::Vector<float> {
        road.start(), ends.nearTower, ends.farTower, road.end()};
    auto from = road.start();

    for (auto index = 1; index < stretches.size(); ++index)
    {
        auto start = stretches[index - 1];
        auto end = stretches[index];
        auto numPieces = std::max(1, (int) std::lround((end - start) / pieceLength));

        for (auto piece = 1; piece <= numPieces; ++piece)
        {
            auto share = (float) piece / (float) numPieces;
            auto to = nearestOf(stations, std::lerp(start, end, share));
            pieces.add({from, to, {}, {}});
            from = to;
        }
    }
}

eacp::Vector<float> Bridge::deckStations() const
{
    auto knots = eacp::Vector<float> {road.start() + nearRampLength,
                                      ends.nearTower,
                                      (ends.nearTower + ends.farTower) * 0.5f,
                                      ends.farTower,
                                      road.end() - farRampLength};

    for (auto& point: road.points)
        knots.add(point.station);

    std::ranges::sort(knots);
    auto stations = eacp::Vector<float> {knots.front()};

    for (auto knot: knots)
    {
        auto from = stations.back();
        auto numSteps = (int) std::ceil((knot - from) / longestDeckStep);

        for (auto step = 1; step < numSteps; ++step)
            stations.add(std::lerp(from, knot, (float) step / (float) numSteps));

        if (numSteps > 0)
            stations.add(knot);
    }

    return stations;
}
} // namespace blendiny::Bridges
