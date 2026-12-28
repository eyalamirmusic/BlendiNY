#pragma once

#include "Clip.h"

#include <cstdint>

namespace blendiny::Sound
{
// The noise behind every generated clip, the same on every platform. A copy
// repeats the draws that follow it.
class RandomStream
{
public:
    explicit RandomStream(std::uint32_t seed)
        : state(seed)
    {
    }

    // -1 to 1. Each call to either function takes one draw.
    double white();

    // 0 to 1.
    double unit();

private:
    std::uint32_t next();

    std::uint32_t state;
};

// One step on each kind of ground.
struct Footsteps
{
    Clip road;
    Clip concrete;
    Clip stone;
    Clip tile;
    Clip wood;
    Clip soft;
    Clip grass;
    Clip gravel;
    Clip sand;
};

struct RowingStroke
{
    Clip lock;
    Clip pull;
    Clip drip;
};

struct CityClips
{
    // Noise loops, silent at both ends.
    Clip rumble;
    Clip rush;
    Clip hiss;
    Clip leaves;

    // One-second loops of whole cycles.
    Clip hum;
    Clip engine;
    Clip drive;

    Footsteps footsteps;

    // Wheels over a bridge or rail joint.
    Clip joint;

    // Released by a vehicle's air brake.
    Clip air;

    Clip latch;
    Clip doors;
    Clip chime;
    Clip gull;
    Clip horn;
    Clip brake;
    eacp::Array<Clip, 2> birds;

    // A fountain, as a noise loop silent at both ends.
    Clip wash;

    Clip cup;

    // The tags on a dog's collar, and its paws.
    Clip tags;
    Clip scuff;

    eacp::Array<RowingStroke, 3> rowing;

    Clip bikeLock;

    // A loop of 40 clicks a second.
    Clip freewheel;

    // The horse, its harness and the carriage's springs.
    eacp::Array<Clip, 4> hooves;
    Clip tack;
    Clip spring;
};

// Computes every clip, always with the same samples. Slow enough to keep off
// the audio thread.
CityClips makeCityClips();
} // namespace blendiny::Sound
