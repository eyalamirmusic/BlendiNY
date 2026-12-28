#pragma once

#include <blendiny/Bridges/Bridge.h>
#include <blendiny/Movement/CollisionWorld.h>

#include <array>
#include <optional>

namespace blendiny::Pedestrians
{
// Four corners in order, seen from above in world space. Convex.
struct PlanQuad
{
    PlanQuad() = default;
    explicit PlanQuad(const std::array<World::PointXZ, 4>& cornersToUse);

    // 0 inside.
    double distanceTo(Movement::PlanVector point) const;

    std::array<World::PointXZ, 4> corners;
    Movement::PlanBounds bounds;
};

// One straight stretch of a bridge's road or path.
struct DeckStretch
{
    // Metres above sea level.
    double topAt(Movement::PlanVector point) const;

    PlanQuad quad;
    Movement::PlanVector start;

    // Of length 1.
    Movement::PlanVector direction;

    double length = 0.0;
    double startTop = 0.0;
    double endTop = 0.0;
    double depth = 0.0;
};

// What the bridges have in the way of people on the ground.
class BridgeObstacles
{
public:
    // Taller than anyone.
    static constexpr auto headroom = 2.1;

    // Keeps a reference to the world.
    BridgeObstacles(const eacp::Vector<Bridges::Bridge>& bridges,
                    const Movement::CollisionWorld& worldToUse);

    // Those that reach into the area, grown by `margin`, or nothing where none could
    // be in anyone's way.
    std::optional<BridgeObstacles> within(const Movement::PlanBounds& area,
                                          float margin) const;

    // Whether a support, or a deck without headroom, is closer than `clearance`.
    bool isBlocked(Movement::PlanVector point, double clearance) const;

    // Whether the point is above or below a deck that runs the same way or the
    // opposite one. The direction is of length 1.
    bool isAlongDeck(Movement::PlanVector point, World::PointXZ direction) const;

private:
    explicit BridgeObstacles(const Movement::CollisionWorld& worldToUse);

    void add(const Bridges::Bridge& bridge, const Landmarks::Deck& deck);
    bool canBeLow(const DeckStretch& deck) const;
    bool isLowAt(const DeckStretch& deck, Movement::PlanVector point) const;

    const Movement::CollisionWorld* world = nullptr;
    eacp::Vector<PlanQuad> supports;
    eacp::Vector<DeckStretch> decks;

    // Some of the decks.
    eacp::Vector<DeckStretch> lowDecks;
};
} // namespace blendiny::Pedestrians
