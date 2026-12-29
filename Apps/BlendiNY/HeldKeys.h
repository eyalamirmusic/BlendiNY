#pragma once

#include <eacp/Graphics/Input/GameInputQueue.h>

#include <bitset>

// The keys that are down, without those dropped since they were pressed.
class HeldKeys
{
public:
    // Call once a frame, before the others.
    void update(const eacp::Graphics::GameInputFrame& keys);

    bool isDown(std::uint16_t key) const;

    // Every key now down counts as up until it is pressed again.
    void drop();

private:
    std::bitset<eacp::Graphics::GameInputFrame::keyCount> down;
    std::bitset<eacp::Graphics::GameInputFrame::keyCount> dropped;
};
