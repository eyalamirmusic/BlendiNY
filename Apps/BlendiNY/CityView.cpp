#include "CityView.h"

#include <blendiny/City/CityMeshes.h>
#include <blendiny/City/CityTrees.h>
#include <blendiny/City/StreetCovers.h>

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <span>
#include <utility>

using namespace eacp;

namespace
{
constexpr auto pointsPerSpeedStep = 40.f;
constexpr auto secondsBetweenLogs = 1.0;

EACPModels::SceneCamera sceneCameraOf(const blendiny::View::CameraPose& camera)
{
    auto scene = EACPModels::SceneCamera {};
    scene.eye = camera.position;
    scene.view = camera.getView();
    scene.verticalFov = camera.verticalFov;
    scene.nearPlane = camera.nearPlane;

    return scene;
}
} // namespace

CityView::CityView(const blendiny::View::FlyingCamera& start,
                   blendiny::Render::WallColours wallColours)
    : wallRenderer(samplesPerPixel, wallColours)
    , treeRenderer(samplesPerPixel, blendiny::City::treeForms())
    , player(start)
{
    setSampleCount(1);
    setHandlesMouseEvents(true);
    shadowCaster.addSource(carRenderer);
    shadowCaster.addSource(peopleRenderer);
    shadowCaster.addSource(signalRenderer);
    shadowCaster.addSource(furnitureRenderer);
    // First, so that the city reuses the memory it needs only while loading.
    loadBakedLight();
    loadGroundTextures();
    loadWallScans();
    loadStreetCovers();
    loadCity();
    setContinuous(true);
}

void CityView::loadCity()
{
    LOG("Building the city...");
    auto uploadMilliseconds = 0.0;
    auto trees = Vector<Vector<blendiny::Shapes::TreeInstance>> {};
    auto laneGuides = Vector<blendiny::City::LaneGuide> {};
    auto covers = Vector<blendiny::Render::CutCell> {};

    auto upload = [&](blendiny::City::BuiltTile tile)
    {
        auto stopwatch = Time::Stopwatch {};
        renderer.add(tile.meshes.groundAndRoofs);
        wallRenderer.add(tile.meshes.walls);
        paintRenderer.add(tile.roadPaint);
        roofDetailRenderer.add(tile.meshes.roofDetails);
        waterRenderer.addPond(tile.meshes.ponds);
        screenRenderer.add(tile.meshes.screens);
        trees.add(std::move(tile.meshes.trees));

        for (auto& guide: tile.laneGuides)
            laneGuides.add(guide);

        for (auto cover: tile.covers)
            covers.add(cover);

        renderer.add(tile.sportsGrounds.surfaces);
        paintRenderer.add(tile.sportsGrounds.lines);
        rodRenderer.add(tile.sportsGrounds.rods);
        uploadMilliseconds += stopwatch.elapsedMilliseconds();
    };

    auto stopwatch = Time::Stopwatch {};
    auto city = blendiny::City::CityMeshes::embedded(upload);
    auto buildMilliseconds = stopwatch.elapsedMilliseconds() - uploadMilliseconds;

    loadRoadWear(std::move(laneGuides), std::move(covers));

    stopwatch.restart();
    auto treeTiles = Vector<std::span<const std::byte>> {};

    for (auto& ofTile: trees)
        treeTiles.add(blendiny::City::treeTileOf(ofTile));

    shadowCaster.addSource(roofDetailRenderer);
    shadowCaster.addSource(treeRenderer);

    renderer.addWithoutShadow(city.coastalLand);
    waterRenderer.add(city.sea);
    treeRenderer.setTiles(treeTiles);

    auto& farGround = city.farLand.front();
    renderer.addWithoutShadow(farGround);

    for (auto& farBuildings: std::span {city.farLand}.subspan(1))
        renderer.add(farBuildings);

    for (auto& bridge: city.bridges)
        for (auto& piece: bridge)
            renderer.add(piece);

    for (auto& group: city.rods)
        rodRenderer.add(group);

    shadowCaster.addSource(rodRenderer);

    LOG("Built ",
        renderer.meshCount() + wallRenderer.meshCount() + paintRenderer.meshCount()
            + waterRenderer.meshCount(),
        " meshes and ",
        treeRenderer.treeCount(),
        " trees in ",
        buildMilliseconds,
        " ms and uploaded them in ",
        uploadMilliseconds + stopwatch.elapsedMilliseconds(),
        " ms");
}

void CityView::setControls(Graphics::Window& newWindow,
                           Graphics::GameInput& newInput)
{
    window = &newWindow;
    input = &newInput;
    sound.emplace();
    window->events.onActivationChanged = [this](bool isKey)
    { sound->setFocused(isKey); };
    loadCollisionWorld();
}

void CityView::loadCollisionWorld()
{
    using blendiny::Movement::CollisionWorld;
    using blendiny::Movement::PickupStreets;

    auto loaded = std::make_shared<std::shared_ptr<const LoadedCity>>();
    auto stopwatch = Time::Stopwatch {};

    auto load = [loaded] { *loaded = LoadedCity::embedded(); };

    auto startUsing = [this, loaded, stopwatch]
    {
        auto city = *loaded;
        auto world = std::shared_ptr<const CollisionWorld> {city, &city->getWorld()};

        if (hasTraffic)
        {
            traffic.start(city);
            world = traffic.getWorld();
        }

        if (hasPeople)
            people.start(city);

        player.setWorld(world);
        driver.setWorld(
            world,
            std::shared_ptr<const PickupStreets> {city, &city->getPickupStreets()});
        showParkedCars(*city);
        showTrafficSignals(*city);
        furnitureRenderer.setObjects(std::span {city->getStreetFurniture()});

        if (firstCarView)
        {
            driver.getIn(player);
            driver.setView(*firstCarView);
        }

        LOG("Walking is possible after another ",
            stopwatch.elapsedMilliseconds(),
            " ms in the background");

        if (sound)
            loadSound(city);

        if (hasPeople)
            loadCrossings(city);
    };

    backgroundLoading.submit({.work = load, .onMainThread = startUsing});
}

void CityView::loadBakedLight()
{
    using blendiny::Render::BakedLightLevels;

    struct Loading
    {
        std::optional<BakedLightLevels> levels;
        double milliseconds = 0.0;
    };

    auto loading = std::make_shared<Loading>();

    auto load = [loading]
    {
        auto stopwatch = Time::Stopwatch {};
        loading->levels = BakedLightLevels::embedded();
        loading->milliseconds = stopwatch.elapsedMilliseconds();
    };

    auto upload = [this, loading]
    {
        auto stopwatch = Time::Stopwatch {};
        bakedLight.start(*loading->levels);
        loading->levels.reset();

        LOG("Decoded the baked light in ",
            loading->milliseconds,
            " ms in the background and uploaded it in ",
            stopwatch.elapsedMilliseconds(),
            " ms");
    };

    backgroundLoading.submit({.work = load, .onMainThread = upload});
}

void CityView::loadWallScans()
{
    using blendiny::Render::WallScanLevels;
    auto levels = std::make_shared<std::optional<WallScanLevels>>();

    auto load = [levels] { *levels = WallScanLevels::embedded(); };

    auto upload = [this, levels]
    {
        wallRenderer.setWallScans(wallScans.emplace(**levels));
        levels->reset();
    };

    backgroundLoading.submit({.work = load, .onMainThread = upload});
}

void CityView::loadStreetCovers()
{
    struct Loading
    {
        GPU::MipChain plates;
        Vector<blendiny::Render::CoverMesh> meshes;
    };

    auto loading = std::make_shared<Loading>();

    auto load = [loading]
    {
        loading->plates = blendiny::Render::coverPlateLevels();
        loading->meshes = blendiny::City::sohoCoverMeshes(
            blendiny::World::Soho::embedded(), blendiny::World::Terrain::embedded());
    };

    auto upload = [this, loading]
    {
        coverRenderer.setPlates(coverPlates.emplace(loading->plates));

        for (auto& mesh: loading->meshes)
            coverRenderer.add(mesh);
    };

    backgroundLoading.submit({.work = load, .onMainThread = upload});
}

void CityView::loadGroundTextures()
{
    using blendiny::Render::GroundTextureLevels;

    struct Loading
    {
        std::optional<GroundTextureLevels> levels;
        double milliseconds = 0.0;
    };

    auto loading = std::make_shared<Loading>();

    auto load = [loading]
    {
        auto stopwatch = Time::Stopwatch {};
        loading->levels = GroundTextureLevels::embedded();
        loading->milliseconds = stopwatch.elapsedMilliseconds();
    };

    auto upload = [this, loading]
    {
        auto stopwatch = Time::Stopwatch {};
        renderer.setGroundTextures(groundTextures.emplace(*loading->levels));
        loading->levels.reset();

        LOG("Decoded the ground's textures in ",
            loading->milliseconds,
            " ms in the background and uploaded them in ",
            stopwatch.elapsedMilliseconds(),
            " ms");
    };

    backgroundLoading.submit({.work = load, .onMainThread = upload});
}

void CityView::loadRoadWear(Vector<blendiny::City::LaneGuide> guides,
                            Vector<blendiny::Render::CutCell> covers)
{
    struct Loading
    {
        Vector<blendiny::City::LaneGuide> guides;
        Vector<blendiny::Render::CutCell> covers;
        std::optional<blendiny::Render::RoadWearMap> map;
        double milliseconds = 0.0;
    };

    auto loading = std::make_shared<Loading>();
    loading->guides = std::move(guides);
    loading->covers = std::move(covers);

    auto load = [loading]
    {
        auto stopwatch = Time::Stopwatch {};
        loading->map = blendiny::City::roadWearMapOf(
            loading->guides, blendiny::World::PavementSurvey::embedded());

        for (auto cover: loading->covers)
            loading->map->addCover(cover);

        loading->milliseconds = stopwatch.elapsedMilliseconds();
    };

    auto upload = [this, loading]
    {
        constexpr auto bytesPerMegabyte = 1e6;
        renderer.setRoadWear(roadWear.emplace(*loading->map));

        LOG("Mapped the roads' wear and ",
            loading->covers.size(),
            " iron covers, ",
            loading->map->gpuBytes() / bytesPerMegabyte,
            " MB, in ",
            loading->milliseconds,
            " ms in the background");
        loading->map.reset();
    };

    backgroundLoading.submit({.work = load, .onMainThread = upload});
}

void CityView::showParkedCars(const LoadedCity& city)
{
    auto stopwatch = Time::Stopwatch {};
    auto tiles = Vector<std::span<const blendiny::Render::CarInstance>> {};

    for (auto& cars: city.getParkedCars())
        tiles.add(std::span {cars});

    carRenderer.setParkedCars(tiles);

    LOG("Uploaded ",
        carRenderer.parkedCarCount(),
        " parked cars in ",
        stopwatch.elapsedMilliseconds(),
        " ms");
}

void CityView::showTrafficSignals(const LoadedCity& city)
{
    auto tiles = Vector<std::span<const blendiny::Render::SignalInstance>> {};

    for (auto& posts: city.getTrafficSignals())
        tiles.add(std::span {posts});

    signalRenderer.setPosts(tiles);
}

void CityView::loadSound(std::shared_ptr<const LoadedCity> city)
{
    using blendiny::Sound::CityClips;

    auto clips = std::make_shared<CityClips>();
    auto stopwatch = Time::Stopwatch {};

    auto load = [clips] { *clips = blendiny::Sound::makeCityClips(); };

    auto startPlaying = [this, city, clips, stopwatch]
    {
        sound->start(city, clips);
        LOG("The city is heard after another ",
            stopwatch.elapsedMilliseconds(),
            " ms in the background");
    };

    backgroundLoading.submit({.work = load, .onMainThread = startPlaying});
}

void CityView::loadCrossings(std::shared_ptr<const LoadedCity> city)
{
    using blendiny::Pedestrians::Crossings;

    auto found = std::make_shared<std::shared_ptr<const Crossings>>();
    auto stopwatch = Time::Stopwatch {};

    auto load = [city, found] { *found = city->findCrossings(); };

    auto startUsing = [this, found, stopwatch]
    {
        people.setCrossings(*found);
        LOG("People cross the streets after another ",
            stopwatch.elapsedMilliseconds(),
            " ms in the background");
    };

    backgroundLoading.submit({.work = load, .onMainThread = startUsing});
}

void CityView::walk()
{
    player.walk();
}

void CityView::finishLoading()
{
    loadCollisionWorld();
    backgroundLoading.wait();
    bakedLight.finish();
}

void CityView::setCamera(const blendiny::View::FlyingCamera& newCamera)
{
    player.flyFrom(newCamera);
}

void CityView::turnShadowsOff()
{
    shadowFilter = EACPModels::Blocks::ShadowFilter::Off;
}

void CityView::advanceTraffic(double seconds)
{
    traffic.update(trafficViewer(), seconds, driver.getCar());

    auto size = getLocalBounds();
    traffic.putBackParkedCars(Sight {driver.getPose(player), size.w / size.h});
}

void CityView::simulateTraffic(double seconds)
{
    constexpr auto step = blendiny::Traffic::Traffic::stepSeconds;
    advanceTraffic(0.0);

    for (auto left = std::lround(seconds / step); left > 0; --left)
    {
        updatePeople();
        advanceTraffic(step);
    }
}

void CityView::updatePeople()
{
    auto eye = driver.getPose(player).position;

    people.update({.position = {eye.x, eye.z}, .isOnFoot = trafficViewer().isOnFoot},
                  traffic.getClock().getSeconds(),
                  traffic.getTraffic(),
                  driver.getCar());
    traffic.setCrossingsInUse(people.getCrossingsInUse());
}

blendiny::Traffic::Viewer CityView::trafficViewer() const
{
    auto eye = driver.getPose(player).position;

    if (driver.isDriving())
    {
        auto car = driver.getCar()->pose();
        return {.position = {(float) car.x, (float) car.z}, .eyeHeight = eye.y};
    }

    return {.position = {eye.x, eye.z},
            .eyeHeight = eye.y,
            .isOnFoot = player.isWalking()};
}

void CityView::drawShadows(GPU::Frame& frame,
                           float aspectRatio,
                           const blendiny::Render::Light& light)
{
    auto camera = driver.getPose(player);
    auto shadowSettings = blendiny::Render::cityShadowSettings(camera.position.y);
    shadowSettings.filter = shadowFilter;
    shadowCaster.setSettings(shadowSettings);
    roofDetailRenderer.setEye(camera.position);
    carRenderer.setEye(camera.position);
    signalRenderer.setEye(camera.position);
    furnitureRenderer.setEye(camera.position);
    treeRenderer.setShadowEye(camera.position);

    shadowCaster.draw(
        frame,
        {.meshes = renderer.shadowCasters(), .walls = wallRenderer.uploadedMeshes()},
        sceneCameraOf(camera),
        aspectRatio,
        light.towardsSun);

    renderer.setShadow(shadowCaster);
    coverRenderer.setShadow(shadowCaster);
    wallRenderer.setShadow(shadowCaster);
    waterRenderer.setShadow(shadowCaster);
    paintRenderer.setShadow(shadowCaster);
    roofDetailRenderer.setShadow(shadowCaster);
    treeRenderer.setShadow(shadowCaster);
    carRenderer.setShadow(shadowCaster);
    peopleRenderer.setShadow(shadowCaster);
    signalRenderer.setShadow(shadowCaster);
    furnitureRenderer.setShadow(shadowCaster);
    rodRenderer.setShadow(shadowCaster);
}

std::string CityView::describeLastFrame() const
{
    constexpr auto bytesPerMegabyte = 1.0e6;
    auto& drawn = renderer.lastDrawn();
    auto& drawnCovers = coverRenderer.lastDrawn();
    auto& drawnWalls = wallRenderer.lastDrawn();
    auto& drawnPaint = paintRenderer.lastDrawn();
    auto& drawnTrees = treeRenderer.lastDrawn();
    auto& drawnWater = waterRenderer.lastDrawn();
    auto& drawnRoofDetails = roofDetailRenderer.lastDrawn();
    auto& drawnScreens = screenRenderer.lastDrawn();
    auto& drawnCars = carRenderer.lastDrawn();
    auto& drawnPeople = peopleRenderer.lastDrawn();
    auto& drawnSignals = signalRenderer.lastDrawn();
    auto& drawnFurniture = furnitureRenderer.lastDrawn();
    auto& solidRods = rodRenderer.lastDrawnSolid();
    auto& thinRods = rodRenderer.lastDrawnThin();
    auto gpuBytes = renderer.gpuBytes() + wallRenderer.gpuBytes()
                    + paintRenderer.gpuBytes() + treeRenderer.gpuBytes()
                    + waterRenderer.gpuBytes() + roofDetailRenderer.gpuBytes()
                    + carRenderer.gpuBytes() + signalRenderer.gpuBytes()
                    + furnitureRenderer.gpuBytes() + peopleRenderer.gpuBytes()
                    + rodRenderer.gpuBytes() + screenRenderer.gpuBytes()
                    + coverRenderer.gpuBytes();
    auto shadowTriangles = std::int64_t {};

    for (auto cascade = 0; cascade < shadowCaster.cascadeCount(); ++cascade)
        shadowTriangles += shadowCaster.lastDrawn(cascade).triangles;

    return Strings::format(
        "{} meshes, {} trees, {} parked cars, {} moving cars, "
        "{} people, {} signals, {} street objects, {} rods, "
        "{} triangles, {} triangles in shadow maps, "
        "{:.1f} MB of buffers, {:.1f} MB of shadow maps",
        drawn.meshes + drawnWalls.meshes + drawnPaint.meshes + drawnWater.meshes
            + drawnRoofDetails.meshes + drawnScreens.meshes + drawnCovers.meshes,
        drawnTrees.nearTrees + drawnTrees.farTrees,
        drawnCars.parkedCars,
        drawnCars.movingCars,
        drawnPeople.people,
        drawnSignals.posts,
        drawnFurniture.objects,
        solidRods.rods + thinRods.rods,
        drawn.triangles + drawnWalls.triangles + drawnPaint.triangles
            + drawnTrees.triangles + drawnWater.triangles
            + drawnRoofDetails.triangles + drawnCars.triangles
            + drawnSignals.triangles + drawnFurniture.triangles
            + drawnPeople.triangles + solidRods.triangles + thinRods.triangles
            + drawnScreens.triangles + drawnCovers.triangles,
        shadowTriangles,
        (double) gpuBytes / bytesPerMegabyte,
        (double) shadowCaster.gpuBytes() / bytesPerMegabyte);
}

float CityView::cameraHeightAboveGround() const
{
    auto eye = driver.getPose(player).position;

    return eye.y - terrain.heightAt({eye.x, eye.z});
}

void CityView::render(GPU::Frame& frame)
{
    auto stopwatch = Time::Stopwatch {};
    auto camera = driver.getPose(player);
    auto height = cameraHeightAboveGround();
    auto light = blendiny::Render::lightAt(camera.position, height);
    renderer.setLight(light);
    coverRenderer.setLight(light);
    carRenderer.setLight(light);
    peopleRenderer.setLight(light);
    signalRenderer.setLight(light);
    furnitureRenderer.setLight(light);
    rodRenderer.setLight(light);
    signalRenderer.setPhase(
        blendiny::Traffic::signalPhaseAt(traffic.getClock().getSeconds()));
    wallRenderer.setLight(light);
    paintRenderer.setLight(light);
    treeRenderer.setLight(light);
    waterRenderer.setLight(light);
    waterRenderer.setTime((float) waterSeconds);
    screenRenderer.setLight(light);
    screenRenderer.setTime((float) waterSeconds);
    roofDetailRenderer.setLight(light);
    sky.setLight(light);

    auto size = frame.pixelSize();
    auto aspectRatio = size.x / size.y;
    placeCar();
    carRenderer.setMovingCars(traffic.getCars());
    carRenderer.setMissingParkedCars(traffic.getMovedParkedCars());
    updatePeople();
    peopleRenderer.setPeople(people.getPeople(), camera.position);
    drawShadows(frame, aspectRatio, light);

    {
        auto viewProjection = camera.getViewProjection(aspectRatio);
        auto pass = scene.beginPass(frame, light.horizon);
        wallRenderer.draw(pass, viewProjection);
        renderer.draw(pass, viewProjection);
        coverRenderer.draw(pass, viewProjection);
        paintRenderer.draw(pass, viewProjection, camera.position, {size.x, size.y});
        roofDetailRenderer.draw(pass, viewProjection);
        screenRenderer.draw(pass, viewProjection);
        carRenderer.draw(pass, viewProjection);
        peopleRenderer.draw(pass, viewProjection);
        signalRenderer.draw(pass, viewProjection);
        furnitureRenderer.draw(pass, viewProjection);
        rodRenderer.drawSolid(
            pass, viewProjection, camera.position, {size.x, size.y});
        treeRenderer.draw(pass, viewProjection, camera.position);
        waterRenderer.draw(pass, viewProjection, camera.position);
        sky.draw(pass, viewProjection);
        rodRenderer.drawThin(
            pass, viewProjection, camera.position, {size.x, size.y});
    }

    scene.present(frame, sceneCameraOf(camera), light, bakedLight.shown());

    if (credits.isOpen())
        drawCredits(frame);

    recordingMilliseconds = stopwatch.elapsedMilliseconds();
}

void CityView::showCredits(float scroll)
{
    credits.open();
    credits.scrollBy(scroll);
}

void CityView::drawCredits(GPU::Frame& frame)
{
    if (!creditsRenderer)
        creditsRenderer.emplace();

    creditsRenderer->draw(frame, credits);
}

void CityView::placeCar()
{
    using blendiny::Render::CarVisibility;

    if (auto* car = driver.getCar())
    {
        carRenderer.setPlayerCar(carBody.follow(*car, driver.getStance()),
                                 driver.isCarVisible() ? CarVisibility::Seen
                                                       : CarVisibility::ShadowOnly);
        return;
    }

    carBody.takeAway();
    carRenderer.setPlayerCar(std::nullopt);
}

void CityView::update(Threads::FrameTime time)
{
    waterSeconds += time.delta;
    bakedLight.advance((float) time.delta);

    if (window == nullptr || window->isVisible())
        advanceTraffic(time.delta);

    // After the traffic, so that the player's car meets it where it is drawn.
    if (window != nullptr && input != nullptr)
        moveCamera((float) time.delta);

    logFrames(time);
}

void CityView::moveCamera(float seconds)
{
    using namespace Graphics;

    auto step = credits.update(input->snapshot(), window->isMouseLocked(), seconds);
    const auto& keys = step.cityKeys;

    if (step.mouseLock)
        window->setMouseLocked(*step.mouseLock);

    if (keys.wasPressed(KeyCode::Escape))
        window->setMouseLocked(false);

    auto axis = [&](std::uint16_t positive, std::uint16_t negative)
    { return (float) keys.isDown(positive) - (float) keys.isDown(negative); };

    auto forward =
        axis(KeyCode::W, KeyCode::S) + axis(KeyCode::UpArrow, KeyCode::DownArrow);

    auto frame = blendiny::View::PlayerInput {};
    frame.move = {axis(KeyCode::D, KeyCode::A),
                  axis(KeyCode::E, KeyCode::Q),
                  std::clamp(forward, -1.f, 1.f)};

    if (window->isMouseLocked())
        frame.look = {keys.mouseDelta().x, keys.mouseDelta().y};

    frame.turn = axis(KeyCode::RightArrow, KeyCode::LeftArrow);
    frame.speedSteps = std::exchange(pendingSpeedSteps, 0.f);
    frame.fast = keys.isDown(KeyCode::Shift) || keys.isDown(KeyCode::RightShift);
    frame.jump = keys.isDown(KeyCode::Space) || keys.wasPressed(KeyCode::Space);
    frame.switchMode = keys.wasPressed(KeyCode::F);
    frame.seconds = seconds;

    updateDriver(keys, seconds);

    if (!driver.isDriving())
        player.update(frame, people.getCrowd());

    auto camera = driver.getPose(player);
    auto isFlying = !driver.isDriving() && !player.isWalking();
    auto flyingHeight =
        isFlying ? std::optional {cameraHeightAboveGround()} : std::nullopt;
    sound->update({.camera = camera.position,
                   .flyingHeight = flyingHeight,
                   .walker = driver.isDriving() ? nullptr : player.getWalker(),
                   .yaw = camera.yaw,
                   .seconds = seconds,
                   .togglesMute = keys.wasPressed(KeyCode::M)});
}

void CityView::updateDriver(const Graphics::GameInputFrame& keys, float seconds)
{
    using namespace Graphics;

    auto isEitherDown = [&](std::uint16_t letter, std::uint16_t arrow)
    { return keys.isDown(letter) || keys.isDown(arrow); };

    auto axis = [](bool positive, bool negative)
    { return (double) positive - (double) negative; };

    auto controls = blendiny::View::DriverControls {};
    controls.pedals = axis(isEitherDown(KeyCode::W, KeyCode::UpArrow),
                           isEitherDown(KeyCode::S, KeyCode::DownArrow));
    controls.steering = axis(isEitherDown(KeyCode::D, KeyCode::RightArrow),
                             isEitherDown(KeyCode::A, KeyCode::LeftArrow));
    controls.handbrake = keys.isDown(KeyCode::Space);
    controls.lookBack = keys.isDown(KeyCode::X);
    controls.showNextView = keys.wasPressed(KeyCode::C);

    auto climbsWithE = !driver.isDriving() && !player.isWalking();
    controls.getInOrOut =
        keys.wasPressed(KeyCode::V) || (keys.wasPressed(KeyCode::E) && !climbsWithE);
    controls.seconds = seconds;

    if (window->isMouseLocked())
        controls.look = {keys.mouseDelta().x, keys.mouseDelta().y};

    driver.update(player, controls, traffic.getBodies());
    traffic.strike(driver.getPushedBodies());
}

void CityView::logFrames(Threads::FrameTime time)
{
    ++framesSinceLog;
    auto elapsed = time.time - lastLogTime;

    if (elapsed < secondsBetweenLogs)
        return;

    LOG(Strings::format("{:.2f} ms a frame, {:.2f} ms on the GPU, ",
                        elapsed * 1000.0 / framesSinceLog,
                        GPU::Device::shared().lastFrameTimings().milliseconds),
        describeLastFrame());

    lastLogTime = time.time;
    framesSinceLog = 0;
}

void CityView::mouseDown(const Graphics::MouseEvent&)
{
    if (window != nullptr && !credits.isOpen())
        window->setMouseLocked(true);
}

void CityView::mouseWheel(const Graphics::MouseEvent& event)
{
    if (credits.isOpen())
    {
        credits.scrollWithWheel(event);
        return;
    }

    pendingSpeedSteps +=
        event.preciseScrolling ? event.delta.y / pointsPerSpeedStep : event.delta.y;
}
