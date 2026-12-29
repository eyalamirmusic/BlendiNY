#pragma once

#include "CarCamera.h"
#include "Player.h"

#include <blendiny/Movement/Boarding.h>

#include <memory>
#include <optional>
#include <span>

namespace blendiny::View
{
// One frame of input, free of any window or device.
struct DriverControls
{
    // From -1, the brake and then reverse, to 1, the throttle.
    double pedals = 0.0;

    // From -1, full left, to 1, full right.
    double steering = 0.0;

    bool handbrake = false;
    bool lookBack = false;

    // Pointer movement since the last frame, x right and y down.
    Vec2 look {};

    // Each true only in the frame its key goes down.
    bool getInOrOut = false;
    bool showNextView = false;

    // Of a longer frame than Player::longestFrame only that much is played.
    double seconds = 0.0;
};

// Puts a player in a car, drives it, and puts them back on foot or in the air. The
// car stays where it is left, and is taken away once the player is far from it or
// flies.
class Driver
{
public:
    // From how far a parked car is returned to, in metres. From further away
    // another one appears in the nearest lane.
    static constexpr auto returnReach = 24.0;

    static constexpr auto parkedCarReach = 86.0;

    // Nobody can drive until this is called.
    void setWorld(std::shared_ptr<const Movement::CollisionWorld> newWorld,
                  std::shared_ptr<const Movement::PickupStreets> newStreets);

    // Update the player only in frames that end with isDriving() false. Takes the
    // moving cars, near or far, as they are at the end of this frame.
    void update(Player& player,
                const DriverControls& controls,
                std::span<const Movement::Body> movingCars = {});

    // From the pavement or the air. Logs why when there is no car to get into.
    void getIn(const Player& player,
               std::span<const Movement::Body> movingCars = {});

    // Flies up from the car at any speed and takes it away. Does nothing on foot.
    void takeOff(Player& player);

    // The bodies whose velocity, spin or place the last update changed. Valid until
    // the next.
    const eacp::Vector<Movement::Body>& getPushedBodies() const { return pushed; }

    void setView(CarView newView);

    // Both from 0 to 1, and 0 until this is called. They lower the car's grip.
    void setWeather(double newWetness, double newRain);

    // Both are for the car's camera; see CarCamera. Zooming does nothing on foot.
    void zoom(double wheelPixels);
    void setAspectRatio(double newRatio);

    bool isDriving() const { return driving; }

    // The one being driven or the parked one.
    const Movement::Car* getCar() const { return ride ? &ride->car : nullptr; }

    // Only while there is a car.
    CarStance getStance() const { return ride->camera.getStance(); }

    // False in the driver's seat, which is inside the car.
    bool isCarVisible() const;

    // The car's camera while driving and the player's eye otherwise.
    CameraPose getPose(const Player& player) const;

private:
    struct Ride
    {
        Movement::Car car;
        CarCamera camera;
        bool lookingBack = false;

        std::optional<double> streetYaw {};

        // Empty until the street has been looked up.
        std::optional<Movement::PlanVector> streetFoundFrom {};
    };

    std::optional<Movement::CarPose>
        findPlaceForCar(const Player& player,
                        std::span<const Movement::Body> movingCars) const;
    double distanceToCar(const Player& player) const;
    Movement::RoadConditions roadUnderCar();
    eacp::Vector<Movement::Body>
        bodiesInReach(std::span<const Movement::Body> movingCars) const;
    void drive(const DriverControls& controls,
               std::span<const Movement::Body> movingCars);
    void getOut(Player& player, std::span<const Movement::Body> movingCars);

    std::shared_ptr<const Movement::CollisionWorld> world;
    std::shared_ptr<const Movement::PickupStreets> streets;

    std::optional<Ride> ride;
    eacp::Vector<Movement::Body> pushed;
    double aspectRatio = 16.0 / 9.0;
    double wetness = 0.0;
    double rain = 0.0;
    bool driving = false;
    bool stoppingToGetOut = false;
};
} // namespace blendiny::View
