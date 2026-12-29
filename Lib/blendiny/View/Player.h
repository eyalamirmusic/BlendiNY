#pragma once

#include "Flight.h"
#include "FlyingCamera.h"

#include <blendiny/Movement/Walker.h>

#include <memory>
#include <optional>

namespace blendiny::View
{
// One frame of input, free of any window or device.
struct PlayerInput
{
    // -1 to 1 each: x right, y straight up and z forward. Only flying uses y.
    Vec3 move {};

    // Pointer movement since the last frame, x right and y down.
    Vec2 look {};

    // From -1, turning left at a steady rate, to 1, turning right.
    float turn = 0.f;

    // As in FlyingCamera::zoomByWheel().
    float zoomWheelPixels = 0.f;

    // Runs on foot and speeds up flying.
    bool fast = false;

    // Whether jump was down at any time in this frame, so that no tap is missed.
    bool jump = false;

    // True only in the frame the key goes down.
    bool switchMode = false;

    // Of a longer frame than Player::longestFrame only that much is played.
    float seconds = 0.f;
};

// Someone who walks or flies through the city, looking the same way in both.
class Player
{
public:
    static constexpr auto longestFrame = 0.1f;

    explicit Player(const FlyingCamera& start = FlyingCamera {});

    // Nobody can walk until this is called.
    void setWorld(std::shared_ptr<const Movement::CollisionWorld> newWorld);

    // Lands at the standing place nearest to the ground below, or flies on where
    // there is none. Before setWorld() it hovers, and lands once that is called.
    // Keeps the view, which landing by PlayerInput::switchMode resets.
    void walk();

    // Climbs to a view over the city, and widens a view that was zoomed in.
    void fly();

    // Goes on in the air from there, without a climb.
    void flyFrom(const FlyingCamera& newCamera);

    // Goes on on foot from there without zoom, for someone getting out of a vehicle.
    // Only after setWorld(). A jump key that is already held does nothing until it is
    // let go.
    void standAt(Movement::PlanVector position, float yaw, float pitch);

    // On foot, bumps into the crowd, if there is one.
    void update(const PlayerInput& input, Movement::Crowd* crowd = nullptr);

    bool isWalking() const { return walker.has_value(); }

    // Null unless walking. Valid until the next call that is not const.
    const Movement::Walker* getWalker() const { return walker ? &*walker : nullptr; }

    // The eye in both modes.
    const FlyingCamera& getCamera() const { return camera; }

private:
    void switchMode();
    void startLanding();
    void land();
    void takeOff();
    void lookAndZoom(const PlayerInput& input);
    void updateWalking(const PlayerInput& input,
                       float seconds,
                       Movement::Crowd* crowd);
    void moveCameraToEye();
    const World::Terrain* getTerrain() const;

    FlyingCamera camera;
    Flight flight;
    std::shared_ptr<const Movement::CollisionWorld> world;
    std::optional<Movement::Walker> walker;
    bool isWaitingToLand = false;
    bool resetsViewOnLanding = false;
    bool ignoresHeldJump = false;
};
} // namespace blendiny::View
