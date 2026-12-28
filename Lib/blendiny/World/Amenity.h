#pragma once

#include "Points.h"

namespace blendiny::World
{
enum class AmenityKind
{
    Bench,
    HandballCourt,
    Playground,
    BasketballCourt,
    BaseballField,
    TennisCourt,
    HalfBasketballCourt,
    SoccerField,
    VolleyballCourt,
    Pool,
    FootballField,
    HockeyRink
};

// A rectangle in world space: metres, with its width along the local x axis of its
// yaw and its depth along the local z axis. See Angles.h.
struct Amenity
{
    AmenityKind kind = AmenityKind::Bench;

    // The centre, but for a BaseballField home plate, from which the field
    // extends along local z.
    PointXZ position;
    float yaw = 0.f;
    float width = 0.f;
    float depth = 0.f;

    // Playground: 1 adds a bench. BaseballField: 1 adds a backstop. Basketball,
    // tennis and volleyball: bits 0 and 1 fence the local -z and +z ends.
    int flags = 0;
};
} // namespace blendiny::World
