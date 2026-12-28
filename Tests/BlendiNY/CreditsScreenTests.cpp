#include <CreditsScreen.h>

#include <eacp/Graphics/Graphics/Keyboard.h>

#include <NanoTest/NanoTest.h>

using namespace nano;

namespace CreditsScreenTests
{
using namespace eacp::Graphics;

constexpr auto seconds = 1.f / 60.f;
constexpr auto contentHeight = 2000.f;
constexpr auto viewHeight = 500.f;

// Feeds the screen what a keyboard and a mouse would.
struct Player
{
    CreditsScreen::Step step() { return screen.update(input(), isLocked, seconds); }

    // Follows the lock the way the window does.
    void advance()
    {
        if (auto lock = step().mouseLock)
            isLocked = *lock;
    }

    void tap(std::uint16_t key)
    {
        queue.keyChanged(key, true, 0.0);
        advance();
        queue.keyChanged(key, false, 0.0);
        advance();
    }

    const GameInputFrame& input() { return queue.snapshot(0.0); }

    GameInputQueue queue {GameInputQueue::defaultCapacity};
    CreditsScreen screen;
    bool isLocked = true;
};

auto tCreditsKeysPass = test("CreditsScreen/leavesTheKeysToTheCityWhileClosed") = []
{
    auto player = Player {};
    player.queue.keyChanged(KeyCode::W, true, 0.0);
    player.queue.keyChanged(KeyCode::Escape, true, 0.0);
    auto step = player.step();

    check(step.cityKeys.isDown(KeyCode::W));
    check(step.cityKeys.wasPressed(KeyCode::Escape));
    check(!step.mouseLock);
};

auto tCreditsIgnoreInput = test("CreditsScreen/ignoresAllCityInputWhileOpen") = []
{
    auto player = Player {};
    player.queue.keyChanged(KeyCode::W, true, 0.0);
    player.tap(KeyCode::F1);
    check(player.screen.isOpen());

    constexpr std::uint16_t cityKeys[] = {KeyCode::W,
                                          KeyCode::A,
                                          KeyCode::S,
                                          KeyCode::D,
                                          KeyCode::E,
                                          KeyCode::Q,
                                          KeyCode::F,
                                          KeyCode::C,
                                          KeyCode::V,
                                          KeyCode::X,
                                          KeyCode::M,
                                          KeyCode::Space,
                                          KeyCode::Shift,
                                          KeyCode::RightShift,
                                          KeyCode::UpArrow,
                                          KeyCode::DownArrow,
                                          KeyCode::LeftArrow,
                                          KeyCode::RightArrow};

    for (auto key: cityKeys)
        player.queue.keyChanged(key, true, 0.0);

    player.queue.mouseMoved({30.f, 40.f}, 0.0);
    auto step = player.step();

    for (auto key: cityKeys)
    {
        check(!step.cityKeys.isDown(key));
        check(!step.cityKeys.wasPressed(key));
    }

    check(step.cityKeys.mouseDelta().x == 0.f);
    check(step.cityKeys.mouseDelta().y == 0.f);
};

auto tCreditsFreeMouse = test("CreditsScreen/freesTheMouseAndLocksItAgain") = []
{
    for (auto closingKey: {KeyCode::F1, KeyCode::Escape})
    {
        auto player = Player {};
        player.tap(KeyCode::F1);
        check(player.screen.isOpen());
        check(!player.isLocked);

        player.tap(closingKey);
        check(!player.screen.isOpen());
        check(player.isLocked);
    }
};

auto tCreditsMouseStays = test("CreditsScreen/leavesAFreeMouseFree") = []
{
    auto player = Player {};
    player.isLocked = false;
    player.tap(KeyCode::F1);
    player.tap(KeyCode::Escape);

    check(!player.screen.isOpen());
    check(!player.isLocked);
};

auto tCreditsEscape = test("CreditsScreen/keepsTheClosingEscapeFromTheCity") = []
{
    auto player = Player {};
    player.tap(KeyCode::F1);
    player.queue.keyChanged(KeyCode::Escape, true, 0.0);

    check(!player.step().cityKeys.wasPressed(KeyCode::Escape));
    check(!player.screen.isOpen());
    check(!player.step().cityKeys.wasPressed(KeyCode::Escape));
};

auto tCreditsHeldKey = test("CreditsScreen/givesHeldKeysBackAfterClosing") = []
{
    auto player = Player {};
    player.queue.keyChanged(KeyCode::W, true, 0.0);
    player.tap(KeyCode::F1);
    player.tap(KeyCode::F1);

    check(player.step().cityKeys.isDown(KeyCode::W));
};

auto tCreditsScroll = test("CreditsScreen/scrollsWithinTheContent") = []
{
    auto player = Player {};
    player.tap(KeyCode::F1);
    player.screen.setHeights(contentHeight, viewHeight);

    player.screen.scrollBy(-100.f);
    check(player.screen.getScroll() == 0.f);

    player.tap(KeyCode::PageDown);
    check(player.screen.getScroll() > 0.f);
    check(player.screen.getScroll() < viewHeight);

    player.tap(KeyCode::End);
    check(player.screen.getScroll() == contentHeight - viewHeight);

    player.tap(KeyCode::DownArrow);
    check(player.screen.getScroll() == contentHeight - viewHeight);

    player.tap(KeyCode::Home);
    check(player.screen.getScroll() == 0.f);

    player.tap(KeyCode::DownArrow);
    check(player.screen.getScroll() > 0.f);
};

auto tCreditsWheel = test("CreditsScreen/scrollsWithTheWheel") = []
{
    auto screen = CreditsScreen {};
    screen.open();
    screen.setHeights(contentHeight, viewHeight);

    screen.scrollWithWheel({.delta = {0.f, -25.f}, .preciseScrolling = true});
    check(screen.getScroll() == 25.f);

    screen.scrollWithWheel({.delta = {0.f, -1.f}});
    check(screen.getScroll() == 65.f);

    screen.scrollWithWheel({.delta = {0.f, 10.f}});
    check(screen.getScroll() == 0.f);
};

auto tCreditsShort = test("CreditsScreen/doesNotScrollWhatFits") = []
{
    auto screen = CreditsScreen {};
    screen.open();
    screen.scrollBy(300.f);
    screen.setHeights(viewHeight, contentHeight);

    check(screen.getScroll() == 0.f);
};
} // namespace CreditsScreenTests
