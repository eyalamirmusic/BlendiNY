#pragma once

#include "LoadedCity.h"
#include "MovedParkedCars.h"
#include "Sight.h"
#include "StruckCars.h"
#include "TrafficBodies.h"

#include <blendiny/Render/CarInstance.h>
#include <blendiny/Traffic/Traffic.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <span>

// The time that every signal in the city shows. Only frames move it on, so it stands
// still whenever they stop.
class CityClock
{
public:
    static constexpr auto startSeconds = 0.0;

    // Of a longer frame only that much counts, so that nothing catches up.
    static constexpr auto longestFrame =
        blendiny::Traffic::Traffic::maxSecondsPerUpdate;

    // Returns the seconds that passed in the city.
    double advance(double frameSeconds)
    {
        auto passed = std::clamp(frameSeconds, 0.0, longestFrame);
        seconds += passed;
        return passed;
    }

    double getSeconds() const { return seconds; }

private:
    double seconds = startSeconds;
};

// The city's clock, and the moving traffic that keeps to it. The same calls always
// give the same cars. Main thread only.
class CityTraffic
{
public:
    // There are no cars until the first update() after this. Every parked car is in
    // its place again.
    void start(std::shared_ptr<const LoadedCity> city);

    // The city's own, except that hits move its parked cars. For whoever walks or
    // drives among this traffic. Only after start(), which makes a new one.
    std::shared_ptr<const blendiny::Movement::CollisionWorld> getWorld() const
    {
        return scene->world;
    }

    // Call once per frame. The viewer may jump. The traffic yields to the player's
    // car, driven or parked. Null when there is none.
    void update(const blendiny::Traffic::Viewer& viewer,
                double seconds,
                const blendiny::Movement::Car* playerCar = nullptr);

    // Where the cars let people walk over the road, from the next update on.
    void setCrossingsInUse(eacp::Vector<blendiny::Traffic::CrossingInUse> crossings);

    // Null before start(). Valid until the next start().
    const blendiny::Traffic::Traffic* getTraffic() const
    {
        return scene ? &scene->traffic : nullptr;
    }

    // Knocks away the cars that the player's car has pushed since the last update.
    void strike(std::span<const blendiny::Movement::Body> pushed);

    // Those off their lanes, and the parked cars that still slide.
    int struckCarCount() const { return scene ? scene->struck.size() : 0; }

    // Tidies up the parked cars that were hit, and takes away the moving ones that
    // cannot get back to their lanes, wherever nobody can see it.
    void putBackParkedCars(const Sight& sight);

    // Plays that many seconds at once, around a viewer and a car that do not move.
    // With none the cars are where they first appear.
    void simulate(const blendiny::Traffic::Viewer& viewer,
                  double seconds,
                  const blendiny::Movement::Car* playerCar = nullptr);

    const CityClock& getClock() const { return clock; }

    // For CarRenderer::setMovingCars(): the traffic with its lamps on, then the
    // parked cars that hits have moved. Valid until the next call that is not const.
    const eacp::Vector<blendiny::Render::CarInstance>& getCars() const
    {
        return cars;
    }

    // For CarRenderer::setMissingParkedCars(), along with getCars().
    std::span<const int> getMovedParkedCars() const
    {
        return scene ? std::span<const int> {scene->movedParkedCars.getNumbers()}
                     : std::span<const int> {};
    }

    // The traffic, for View::Driver to run into. Valid until the next update.
    const eacp::Vector<blendiny::Movement::Body>& getBodies() const
    {
        return bodies;
    }

private:
    struct Scene
    {
        explicit Scene(std::shared_ptr<const LoadedCity> cityToUse);

        std::shared_ptr<const LoadedCity> city;
        std::shared_ptr<blendiny::Movement::CollisionWorld> world;
        blendiny::Traffic::Traffic traffic;
        StruckCars struck;
        MovedParkedCars movedParkedCars;
    };

    void updateParkedCars();
    void collectCars();

    CityClock clock;
    std::optional<Scene> scene;
    eacp::Vector<blendiny::Render::CarInstance> cars;
    eacp::Vector<blendiny::Movement::Body> bodies;
};
