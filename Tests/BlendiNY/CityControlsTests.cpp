#include "Common.h"

#include <CityControls.h>

#include <eacp/Graphics/Graphics/Keyboard.h>
#include <eacp/Graphics/View/View.h>

#include <initializer_list>

using namespace nano;

namespace CityControlsTests
{
using namespace blendiny;
using World::PointXZ;

namespace KeyCode = eacp::Graphics::KeyCode;

constexpr auto amsterdamAvenuePavement = PointXZ {-2388.5f, -13355.f};
constexpr auto middleOfTheHudson = PointXZ {-2750.f, -3000.f};

// Plays frames of real keys the way the app does.
struct Game
{
    explicit Game(PointXZ start = amsterdamAvenuePavement)
    {
        auto world = std::shared_ptr<const Movement::CollisionWorld> {
            city(), &city()->getWorld()};
        auto camera = View::FlyingCamera {};
        camera.setPosition({start.x, 50.f, start.z});
        camera.setDirection(0.f, 0.f);

        player.flyFrom(camera);
        player.setWorld(world);
        player.walk();
        driver.setWorld(world,
                        std::shared_ptr<const Movement::PickupStreets> {
                            city(), &city()->getPickupStreets()});
    }

    void press(std::uint16_t key) { queue.keyChanged(key, true, 0.0); }
    void release(std::uint16_t key) { queue.keyChanged(key, false, 0.0); }

    void frames(int count)
    {
        for (auto index = 0; index < count; ++index)
            controls.update(
                queue.snapshot(0.0), {.seconds = 1.f / 60.f}, player, driver);
    }

    void tap(std::uint16_t key)
    {
        press(key);
        frames(1);
        release(key);
        frames(1);
    }

    void pressAgain(std::uint16_t key)
    {
        release(key);
        frames(1);
        press(key);
    }

    void turnWheel(float lines, bool isPrecise = false)
    {
        auto event = eacp::Graphics::MouseEvent {};
        event.delta = {0.f, lines};
        event.preciseScrolling = isPrecise;
        controls.turnWheel(event, driver);
    }

    bool isDriving() const { return driver.isDriving(); }
    bool isWalking() const { return !isDriving() && player.isWalking(); }
    bool isFlying() const { return !isDriving() && !player.isWalking(); }

    View::Vec3 eye() const { return player.getCamera().getPosition(); }
    float playerFov() const { return player.getCamera().getVerticalFov(); }
    float shownFov() const { return driver.getPose(player).verticalFov; }

    float distanceIn(int count)
    {
        auto start = eye();
        frames(count);
        return std::hypot(eye().x - start.x, eye().z - start.z);
    }

    eacp::Graphics::GameInputQueue queue;
    CityControls controls;
    View::Player player;
    View::Driver driver;
};

auto tV = test("CityControls/vGetsIntoACarAndOutAgain") = []
{
    auto game = Game {};
    check(game.isWalking());

    game.tap(KeyCode::V);
    check(game.isDriving());

    game.tap(KeyCode::V);
    check(game.isWalking());
};

auto tE = test("CityControls/eGetsOutOfACarButNotIntoOne") = []
{
    auto game = Game {};
    game.tap(KeyCode::E);
    check(game.isWalking());
    check(game.driver.getCar() == nullptr);

    game.tap(KeyCode::V);
    check(game.isDriving());

    game.tap(KeyCode::E);
    check(game.isWalking());
};

auto tEInTheAir = test("CityControls/eOnlyClimbsInTheAir") = []
{
    auto game = Game {};
    game.tap(KeyCode::F);
    game.frames(90);
    check(game.isFlying());

    auto height = game.eye().y;
    game.press(KeyCode::E);
    game.frames(30);
    check(game.isFlying());
    check(game.eye().y > height + 5.f);
};

auto tVInTheAir = test("CityControls/vInTheAirGetsIntoACarOnAStreetBelow") = []
{
    auto game = Game {};
    game.tap(KeyCode::F);
    game.frames(90);
    check(game.isFlying());

    game.tap(KeyCode::V);
    check(game.isDriving());
};

auto tVOverWater = test("CityControls/vFarFromAnyStreetFliesOnWithTheHeldKeys") = []
{
    auto game = Game {middleOfTheHudson};
    check(game.isFlying());

    game.press(KeyCode::W);
    game.frames(1);
    game.tap(KeyCode::V);
    check(game.isFlying());
    check(game.distanceIn(30) > 5.f);
};

auto tF = test("CityControls/fSwitchesBetweenWalkingAndFlying") = []
{
    auto game = Game {};
    game.tap(KeyCode::F);
    check(game.isFlying());

    game.tap(KeyCode::F);
    check(game.isWalking());
};

auto tFInACar = test("CityControls/fTakesOffFromAMovingCarWithoutTheHeldKeys") = []
{
    auto game = Game {};
    game.tap(KeyCode::V);
    game.press(KeyCode::W);
    game.frames(240);
    check(game.isDriving() && game.driver.getCar()->speed > 10.0);

    game.press(KeyCode::F);
    game.frames(1);
    check(game.isFlying());
    check(game.driver.getCar() == nullptr);
    check(game.distanceIn(30) == 0.f);

    game.tap(KeyCode::V);
    check(game.isDriving());

    if (!game.isDriving())
        return;

    game.frames(30);
    check(game.isDriving() && game.driver.getCar()->speed == 0.0);
};

auto tStopping = test("CityControls/fStillTakesOffWhileTheCarStopsForE") = []
{
    auto game = Game {};
    game.tap(KeyCode::V);
    game.press(KeyCode::W);
    game.frames(240);
    game.tap(KeyCode::E);
    check(game.isDriving());

    game.tap(KeyCode::F);
    check(game.isFlying());
};

auto tDroppedOnFoot = test("CityControls/takingOffAndLandingDropTheHeldKeys") = []
{
    auto game = Game {};
    game.press(KeyCode::W);
    check(game.distanceIn(30) > 0.5f);

    game.press(KeyCode::F);
    check(game.distanceIn(30) == 0.f);
    check(game.isFlying());

    game.pressAgain(KeyCode::W);
    check(game.distanceIn(30) > 5.f);

    game.release(KeyCode::F);
    game.tap(KeyCode::F);
    check(game.isWalking());
    check(game.distanceIn(30) == 0.f);

    game.pressAgain(KeyCode::W);
    check(game.distanceIn(30) > 0.5f);
};

auto tDroppedInCar = test("CityControls/gettingInAndOutDropsTheHeldKeys") = []
{
    auto game = Game {};
    game.press(KeyCode::W);
    game.frames(1);
    game.tap(KeyCode::V);
    check(game.isDriving());

    if (!game.isDriving())
        return;

    game.frames(30);
    check(game.driver.getCar()->speed == 0.0);

    game.pressAgain(KeyCode::W);
    game.frames(30);
    check(game.driver.getCar()->speed > 1.0);

    game.tap(KeyCode::E);
    game.frames(200);
    check(game.isWalking());
    check(game.distanceIn(30) == 0.f);

    game.pressAgain(KeyCode::W);
    game.pressAgain(KeyCode::S);
    game.release(KeyCode::W);
    check(game.distanceIn(30) > 0.5f);
};

auto tWheel = test("CityControls/theWheelZoomsThePlayersViewOnFootAndInFlight") = []
{
    auto game = Game {};

    for (auto isFlying: {false, true})
    {
        if (isFlying)
            game.tap(KeyCode::F);

        check(game.isFlying() == isFlying);

        auto fov = game.playerFov();
        game.turnWheel(1.f);
        game.frames(1);
        auto closer = game.playerFov();
        check(closer < fov);

        game.turnWheel(-100.f, true);
        game.frames(1);
        check(std::abs(game.playerFov() - fov) < 0.0001f);
    }
};

auto tWheelInCar = test("CityControls/theWheelZoomsOnlyTheCarsCameraInACar") = []
{
    auto game = Game {};
    game.tap(KeyCode::V);
    game.frames(60);
    check(game.isDriving());

    auto playersFov = game.playerFov();
    auto carsFov = game.shownFov();
    game.turnWheel(1.f);
    game.frames(1);
    check(game.shownFov() < carsFov);

    game.turnWheel(-100.f, true);
    game.frames(1);
    check(std::abs(game.shownFov() - carsFov) < 0.0001f);
    check(game.playerFov() == playersFov);
};
} // namespace CityControlsTests
