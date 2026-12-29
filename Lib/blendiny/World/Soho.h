#pragma once

#include "Points.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace blendiny::World
{
// One street front of a SoHo building. Lengths are in metres, points in world
// space.
struct SohoFront
{
    // A building with several fronts repeats its BIN.
    int bin = 0;

    std::string address;

    // As written in the source, such as "1906 - 1907". Empty when unknown.
    std::string date;
    std::string material;

    // Can be fractional.
    std::optional<float> floors;

    // The middle of the front; the building extends `depth` behind it.
    PointXZ position;
    float width = 0.f;
    float height = 0.f;
    float depth = 0.f;

    // Radians about Y.
    float rotation = 0.f;

    // The street that this front faces, and the building's number there.
    std::string street;
    int number = 0;
};

// The road between two crossings, up to the building fronts at both ends. In world
// metres.
struct SohoBlock
{
    std::string street;

    // On the centre line, at the south end of a road that runs along z and at the west
    // end of one that runs along x.
    PointXZ start;
    bool runsAlongX = false;
    float length = 0.f;

    // From the centre line to the building fronts.
    float halfWidth = 0.f;

    // What the original seeds this road's random numbers with.
    std::uint32_t seed = 0;

    // As in soho.json, which calls Wooster Street asphalt.
    bool isStone = false;
};

// A straight street through the whole district, in world metres.
struct SohoStreet
{
    bool operator==(const SohoStreet&) const = default;

    float centre = 0.f;

    // From the centre line to the building fronts, pavement included.
    float halfWidth = 0.f;

    // Only between the crossings, which are asphalt.
    bool isCobbled = false;
};

struct Soho
{
    // On each side of the road.
    static constexpr auto northSouthPavementWidth = 3.34f;
    static constexpr auto eastWestPavementWidth = 3.3f;

    // From the text of soho.json. Throws std::runtime_error when malformed.
    static Soho parse(std::string_view json);
    static Soho embedded();

    eacp::Vector<SohoFront> heroes;
    eacp::Vector<SohoFront> lots;

    // West to east by x, and north to south by z.
    eacp::Vector<SohoStreet> northSouthStreets;
    eacp::Vector<SohoStreet> eastWestStreets;

    // In the original's order.
    eacp::Vector<SohoBlock> blocks;
};
} // namespace blendiny::World
