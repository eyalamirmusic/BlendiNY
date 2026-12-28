#pragma once

#include "Points.h"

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
};

// A straight street through the whole district, in world metres.
struct SohoStreet
{
    bool operator==(const SohoStreet&) const = default;

    float centre = 0.f;

    // From the centre line to the building fronts, pavement included.
    float halfWidth = 0.f;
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
};
} // namespace blendiny::World
