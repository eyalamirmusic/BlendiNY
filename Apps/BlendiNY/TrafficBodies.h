#pragma once

#include <blendiny/Movement/Body.h>
#include <blendiny/Traffic/Traffic.h>

// The moving cars as the player's car meets them, where they are drawn. Buses keep
// their lanes. The ids are negative, unlike those of parked cars.
eacp::Vector<blendiny::Movement::Body>
    bodiesOf(const blendiny::Traffic::Traffic& traffic);

// The number that the traffic knows the moving car by.
int vehicleNumberOf(const blendiny::Movement::Body& body);

// From 0, in the order that the parked cars are drawn.
int parkedCarNumberOf(const blendiny::Movement::Body& body);

// Any body as the traffic sees it.
blendiny::Traffic::PlayerCar obstacleOf(const blendiny::Movement::Body& body,
                                        const blendiny::World::Terrain& terrain);

// The player's car as the traffic sees it.
blendiny::Traffic::PlayerCar playerCarOf(const blendiny::Movement::Car& car,
                                         const blendiny::World::Terrain& terrain);
