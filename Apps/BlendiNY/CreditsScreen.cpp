#include "CreditsScreen.h"

#include <eacp/Graphics/Graphics/Keyboard.h>

#include <algorithm>
#include <limits>

using namespace eacp;

CreditsScreen::Step CreditsScreen::update(const Graphics::GameInputFrame& keys,
                                          bool isMouseLocked,
                                          float seconds)
{
    using namespace Graphics;

    static const auto noKeys = GameInputFrame {};
    auto togglesCredits = keys.wasPressed(KeyCode::F1);

    if (!opened)
    {
        if (!togglesCredits)
            return {.cityKeys = keys, .mouseLock = std::nullopt};

        open(isMouseLocked);
        return {.cityKeys = noKeys, .mouseLock = false};
    }

    if (togglesCredits || keys.wasPressed(KeyCode::Escape))
    {
        opened = false;
        return {.cityKeys = noKeys, .mouseLock = locksMouseAgain};
    }

    scrollWith(keys, seconds);
    return {.cityKeys = noKeys, .mouseLock = std::nullopt};
}

void CreditsScreen::open(bool isMouseLocked)
{
    opened = true;
    locksMouseAgain = isMouseLocked;
    scroll = 0.f;
}

void CreditsScreen::scrollWith(const Graphics::GameInputFrame& keys, float seconds)
{
    using namespace Graphics;

    constexpr auto pointsPerSecond = 900.f;
    constexpr auto pageShare = 0.9f;
    constexpr auto wholeLength = std::numeric_limits<float>::max();

    auto difference = [](bool forward, bool back)
    { return (float) forward - (float) back; };

    auto arrows =
        difference(keys.isDown(KeyCode::DownArrow), keys.isDown(KeyCode::UpArrow));
    auto pages = difference(keys.wasPressed(KeyCode::PageDown),
                            keys.wasPressed(KeyCode::PageUp));
    scrollBy(arrows * pointsPerSecond * seconds + pages * pageShare * viewHeight);

    if (keys.wasPressed(KeyCode::Home))
        scrollBy(-wholeLength);

    if (keys.wasPressed(KeyCode::End) && lastScroll)
        scrollBy(wholeLength);
}

void CreditsScreen::scrollBy(float distance)
{
    scroll = std::max(scroll + distance, 0.f);

    if (lastScroll)
        scroll = std::min(scroll, *lastScroll);
}

void CreditsScreen::scrollWithWheel(const Graphics::MouseEvent& event)
{
    constexpr auto pointsPerWheelLine = 40.f;
    auto pointsPerStep = event.preciseScrolling ? 1.f : pointsPerWheelLine;
    scrollBy(-event.delta.y * pointsPerStep);
}

void CreditsScreen::setHeights(float newContentHeight, float newViewHeight)
{
    viewHeight = newViewHeight;
    lastScroll = std::max(newContentHeight - newViewHeight, 0.f);
    scrollBy(0.f);
}
