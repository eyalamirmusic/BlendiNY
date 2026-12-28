#pragma once

#include <eacp/Graphics/Input/GameInputQueue.h>
#include <eacp/Graphics/View/View.h>

#include <optional>

// Whether the credits are open and how far they are scrolled. F1 opens and closes
// them, Escape closes them. In points.
class CreditsScreen
{
public:
    struct Step
    {
        // What the city may react to: nothing while the credits are open, and in
        // the frame that closes them.
        const eacp::Graphics::GameInputFrame& cityKeys;

        // Set when the window's mouse must be locked or let go.
        std::optional<bool> mouseLock;
    };

    // Once a frame. The step is valid as long as `keys`.
    Step update(const eacp::Graphics::GameInputFrame& keys,
                bool isMouseLocked,
                float seconds);

    void open(bool isMouseLocked = false);
    bool isOpen() const { return opened; }

    // Positive towards the end.
    void scrollBy(float distance);
    void scrollWithWheel(const eacp::Graphics::MouseEvent& event);

    // What there is to scroll through. Keeps the scroll within it.
    void setHeights(float newContentHeight, float newViewHeight);

    float getScroll() const { return scroll; }

private:
    void scrollWith(const eacp::Graphics::GameInputFrame& keys, float seconds);

    bool opened = false;
    bool locksMouseAgain = false;
    float scroll = 0.f;

    // Unknown until the credits are laid out.
    std::optional<float> lastScroll;
    float viewHeight = 0.f;
};
