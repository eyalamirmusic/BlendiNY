#pragma once

#include "RoadLine.h"

#include <blendiny/Landmarks/Landmark.h>
#include <blendiny/Landmarks/ThinBar.h>

#include <string>

namespace blendiny::Bridges
{
using eacp::Maths::Vec3;
using Landmarks::Solid;
using Landmarks::ThinBar;
using Shapes::SrgbColour;

struct SteelColours
{
    SrgbColour plain;
    SrgbColour edge;
    SrgbColour dark;
};

struct BridgePoint
{
    float offset = 0.f;
    float station = 0.f;
};

// Something that stands on the ground, as a rectangle.
struct Footprint
{
    // Shares of the length and the width from the middle, up to half to each side.
    BridgePoint placeAt(float along, float across) const;

    // Of its middle.
    float station = 0.f;
    float offset = 0.f;

    float length = 0.f;
    float width = 0.f;

    // Metres above sea level.
    float top = 0.f;

    // The way its length runs: radians to the right of the bridge's axis.
    float heading = 0.f;
};

// A `station` is in metres along the axis, away from Manhattan, and an `offset` in
// metres across it, positive to the right for someone who leaves Manhattan. All
// heights are above sea level.
struct Bridge
{
    // The stations at the middle of each.
    struct Ends
    {
        float nearAnchorage = 0.f;
        float nearTower = 0.f;
        float farTower = 0.f;
        float farAnchorage = 0.f;
    };

    // Drawn, or left out, as one.
    struct Piece
    {
        float start = 0.f;
        float end = 0.f;
        eacp::Vector<Solid> solids;
        eacp::Vector<ThinBar> bars;
    };

    // Of the local space of the solids and bars.
    Vec3 at(float offset, float height, float station) const;

    World::PointXZ worldAt(float offset, float station) const;

    // Where there is no upper deck, the lower one's height.
    float upperRoadAt(float station) const;

    // 1 where the decks are apart, down to 0 at the bridge's ends, where they meet.
    float separationAt(float station) const;

    // Goes to the piece around the station, which should be the solid's middle.
    // Call cutIntoPieces() first.
    void add(float station, Solid solid);

    // Goes to the piece around the bar's middle. Call cutIntoPieces() first.
    void addBar(const ThinBar& bar);

    Piece& pieceAt(float station);

    // Pieces of about 300 m that start and end at stations of the decks, some of
    // them at the towers.
    void cutIntoPieces();

    // Where the decks' slope may change, and enough between for a smooth curve.
    eacp::Vector<float> deckStations() const;

    std::string name;

    // Its centre is on the axis at `middle`, and its z points towards Manhattan.
    Landmarks::Frame frame;
    float middle = 0.f;

    RoadLine road;
    Ends ends;

    // From the lower road to the upper one, or 0 without an upper deck.
    float upperDeckRise = 0.f;

    // Of the lower deck.
    float halfWidth = 0.f;

    // Metres between two of deckStations(). A strongly curved span needs less.
    float longestDeckStep = 27.f;

    SteelColours steel;

    // Filled in by the bridge's parts.
    eacp::Vector<Piece> pieces {};
    eacp::Vector<Footprint> footprints {};
};
} // namespace blendiny::Bridges
