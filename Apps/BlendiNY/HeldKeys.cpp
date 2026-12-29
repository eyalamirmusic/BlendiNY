#include "HeldKeys.h"

void HeldKeys::update(const eacp::Graphics::GameInputFrame& keys)
{
    for (auto key = std::uint16_t {0}; key < down.size(); ++key)
    {
        down[key] = keys.isDown(key);

        if (!keys.isDown(key) || keys.wasPressed(key))
            dropped.reset(key);
    }
}

bool HeldKeys::isDown(std::uint16_t key) const
{
    return key < down.size() && down[key] && !dropped[key];
}

void HeldKeys::drop()
{
    dropped = down;
}
