#pragma once

#include "Voice.h"

#include <eacp/Core/Maths/Vec.h>

#include <limits>
#include <optional>

namespace blendiny::Sound
{
// How far the ears move from the body towards the camera.
enum class EarPlacement
{
    // They stay on the body, as when flying, riding or in a menu.
    AtBody,

    BehindWalker,
    BehindBicycle,
    BehindCar
};

struct ListenerInput
{
    // At ear height, in world metres.
    eacp::Maths::Vec3 body;
    eacp::Maths::Vec3 camera;

    // The camera's, in radians: 0 looks uptown (-z) and grows clockwise seen
    // from above.
    float yaw = 0.f;

    // Metres per second. Worked out from how the body moved if empty.
    std::optional<eacp::Maths::Vec3> velocity;

    EarPlacement placement = EarPlacement::AtBody;

    // Since the last update.
    float seconds = 0.f;
};

// gain = power * (1 - distance / reach)^exponent / (1 + rolloff * distance)
struct DistanceRule
{
    float gainAt(float metres) const;

    float power = 1.f;
    float reach = std::numeric_limits<float>::infinity();
    float exponent = 1.f;
    float rolloff = 0.f;

    // Metres. Keeps a source at the ears from counting as closer than this.
    float softening = 0.f;
};

struct PanRule
{
    // The pan of a distant source straight to one side.
    float width = 0.86f;

    // Metres. Keeps close sources near the centre, and evens out their Doppler
    // shift as they pass.
    float softening = 1.44f;
};

struct Source
{
    eacp::Maths::Vec3 position;

    // Metres per second. No Doppler shift if empty.
    std::optional<eacp::Maths::Vec3> velocity;

    DistanceRule distance;
    PanRule pan;

    // Before any Doppler shift.
    float speed = 1.f;
};

// Where the player hears the city from. Main thread only.
class Listener
{
public:
    // Call every 20 to 50 ms: steps of 4 ms or less give no velocity.
    void update(const ListenerInput& input);

    const eacp::Maths::Vec3& getPosition() const { return position; }
    const eacp::Maths::Vec3& getVelocity() const { return velocity; }

    float distanceTo(const eacp::Maths::Vec3& point, float softening = 0.f) const;
    float panTo(const eacp::Maths::Vec3& point, const PanRule& rule = {}) const;

    VoiceTargets targetsFor(const Source& source) const;

    // The pan of a sound on the player's own car, from -1 at its left side to 1 at
    // its right as seen on screen. Narrows as the camera moves away.
    float carPan(float acrossCar) const;

private:
    void updateVelocity(const ListenerInput& input, float metresMoved);
    void updateOffset(const ListenerInput& input, float metresMoved);
    void updateCarPan();

    float dopplerFor(const Source& source) const;

    std::optional<eacp::Maths::Vec3> body;
    eacp::Maths::Vec3 offset;
    eacp::Maths::Vec3 position;
    eacp::Maths::Vec3 velocity;
    eacp::Maths::Vec3 right {1.f, 0.f, 0.f};

    float carSide = 0.f;
    float carWidth = 1.f;
};
} // namespace blendiny::Sound
