#pragma once

#include <blendiny/Bridges/Bridge.h>
#include <blendiny/Movement/CollisionWorld.h>

#include <optional>

namespace blendiny::Pedestrians
{
// An area seen from above in world space.
struct PlanArea
{
    PlanArea() = default;
    explicit PlanArea(World::Ring cornersToUse);

    // 0 inside.
    double distanceTo(Movement::PlanVector point) const;

    World::Ring corners;
    Movement::PlanBounds bounds;
};

// One straight stretch of a bridge's road or path.
struct DeckStretch
{
    // Metres above sea level.
    double topAt(Movement::PlanVector point) const;

    PlanArea area;
    Movement::PlanVector start;

    // Of length 1.
    Movement::PlanVector direction;

    double length = 0.0;
    double startTop = 0.0;
    double endTop = 0.0;
    double depth = 0.0;
};

// What bridges and walls put in the way of people on the ground.
class RouteObstacles
{
public:
    // Taller than anyone.
    static constexpr auto headroom = 2.1;

    // Keeps a reference to the world. The walls are rings in world metres.
    RouteObstacles(const eacp::Vector<Bridges::Bridge>& bridges,
                   const eacp::Vector<World::Ring>& walls,
                   const Movement::CollisionWorld& worldToUse);

    // Those that reach into the area, grown by `margin`, or nothing where none could
    // be in anyone's way.
    std::optional<RouteObstacles> within(const Movement::PlanBounds& area,
                                         float margin) const;

    // Whether a wall, a support or a deck without headroom is closer than
    // `clearance`.
    bool isBlocked(Movement::PlanVector point, double clearance) const;

    // Whether the point is above or below a deck that runs the same way or the
    // opposite one. The direction is of length 1.
    bool isAlongDeck(Movement::PlanVector point, World::PointXZ direction) const;

private:
    explicit RouteObstacles(const Movement::CollisionWorld& worldToUse);

    void add(const Bridges::Bridge& bridge, const Landmarks::Deck& deck);
    bool canBeLow(const DeckStretch& deck) const;
    bool isLowAt(const DeckStretch& deck, Movement::PlanVector point) const;

    const Movement::CollisionWorld* world = nullptr;

    // The walls and the bridges' supports.
    eacp::Vector<PlanArea> solids;

    eacp::Vector<DeckStretch> decks;

    // Some of the decks.
    eacp::Vector<DeckStretch> lowDecks;
};
} // namespace blendiny::Pedestrians
