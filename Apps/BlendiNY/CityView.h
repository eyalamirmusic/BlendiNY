#pragma once

#include "CarBody.h"
#include "CityPeople.h"
#include "CitySound.h"
#include "CityTraffic.h"
#include "CreditsRenderer.h"

#include <blendiny/City/LaneGuides.h>
#include <blendiny/Render/CarRenderer.h>
#include <blendiny/Render/CoverRenderer.h>
#include <blendiny/Render/FadingBakedLight.h>
#include <blendiny/Render/MeshRenderer.h>
#include <blendiny/Render/PeopleRenderer.h>
#include <blendiny/Render/RoadPaintRenderer.h>
#include <blendiny/Render/RodRenderer.h>
#include <blendiny/Render/RoofDetailRenderer.h>
#include <blendiny/Render/SceneTarget.h>
#include <blendiny/Render/ScreenRenderer.h>
#include <blendiny/Render/ShadowCaster.h>
#include <blendiny/Render/SignalRenderer.h>
#include <blendiny/Render/SkyDome.h>
#include <blendiny/Render/StreetObjectRenderer.h>
#include <blendiny/Render/TreeRenderer.h>
#include <blendiny/Render/WallRenderer.h>
#include <blendiny/Render/WaterRenderer.h>
#include <blendiny/View/Driver.h>
#include <blendiny/World/Terrain.h>

#include <eacp/Core/Threads/ThreadPool.h>
#include <eacp/Core/Utils/Time.h>
#include <eacp/GPU/GPU.h>
#include <eacp/Graphics/Input/GameInput.h>
#include <eacp/Graphics/Window/Window.h>

// Loads the whole city but its cars as it is constructed, which blocks.
class CityView final : public eacp::GPU::GPUView
{
public:
    CityView(const blendiny::View::FlyingCamera& start,
             blendiny::Render::WallColours wallColours);

    // Starts loading the cars and what walking and the sound need in the
    // background. Both must outlive the view's last update(). Takes over the
    // window's activation event.
    void setControls(eacp::Graphics::Window& window,
                     eacp::Graphics::GameInput& input);

    // Lands as soon as that is loaded.
    void walk();

    // Gets into a car right after landing. Call before that.
    void driveOnceLanded(blendiny::View::CarView view) { firstCarView = view; }

    // Loads that and the cars before returning. Needs no controls.
    void finishLoading();

    // Flies on from there.
    void setCamera(const blendiny::View::FlyingCamera& newCamera);

    // Opens them that many points from their top.
    void showCredits(float scroll);

    void turnShadowsOff();

    // Call before the first frame.
    void turnLensOff() { scene.turnLensOff(); }

    // Call before anything is loaded.
    void turnTrafficOff() { hasTraffic = false; }

    // Call before anything is loaded.
    void turnPeopleOff() { hasPeople = false; }

    // Lets the traffic drive for one frame of that length.
    void advanceTraffic(double seconds);

    // Lets it drive that long around the camera, among the people who cross the
    // streets. Call after finishLoading().
    void simulateTraffic(double seconds);

    // "12 meshes, 34 trees, 56 parked cars, 7 moving cars, 8 people, 9 signals, 10
    // street objects, 11 rods, 78 triangles, 90 triangles in shadow maps, 12.3 MB of
    // buffers, 83.9 MB of shadow maps", of the last frame.
    std::string describeLastFrame() const;

    // CPU time spent recording the last frame.
    double lastRecordingMilliseconds() const { return recordingMilliseconds; }

    void render(eacp::GPU::Frame& frame) override;
    void update(eacp::Threads::FrameTime time) override;
    void mouseDown(const eacp::Graphics::MouseEvent& event) override;
    void mouseWheel(const eacp::Graphics::MouseEvent& event) override;

private:
    void loadCity();
    void loadCollisionWorld();
    void loadBakedLight();
    void loadGroundTextures();
    void loadWallScans();
    void loadStreetCovers();
    void loadRoadWear(eacp::Vector<blendiny::City::LaneGuide> guides,
                      eacp::Vector<blendiny::Render::CutCell> covers);
    void showParkedCars(const LoadedCity& city);
    void showTrafficSignals(const LoadedCity& city);
    void loadSound(std::shared_ptr<const LoadedCity> city);
    void loadCrossings(std::shared_ptr<const LoadedCity> city);
    float cameraHeightAboveGround() const;
    blendiny::Traffic::Viewer trafficViewer() const;
    void drawShadows(eacp::GPU::Frame& frame,
                     float aspectRatio,
                     const blendiny::Render::Light& light);
    void updatePeople();
    void drawCredits(eacp::GPU::Frame& frame);
    void placeCar();
    void moveCamera(float seconds);
    void updateDriver(const eacp::Graphics::GameInputFrame& keys, float seconds);
    void logFrames(eacp::Threads::FrameTime time);

    static constexpr auto samplesPerPixel = 4;

    std::optional<blendiny::Render::GroundTextures> groundTextures;
    std::optional<blendiny::Render::WallScanTextures> wallScans;
    std::optional<blendiny::Render::RoadWearTextures> roadWear;
    std::optional<blendiny::Render::CoverPlateTexture> coverPlates;

    // Everything that has no renderer of its own below.
    blendiny::Render::MeshRenderer renderer {samplesPerPixel};
    blendiny::Render::CoverRenderer coverRenderer {samplesPerPixel};
    blendiny::Render::RoadPaintRenderer paintRenderer {samplesPerPixel};
    blendiny::Render::WallRenderer wallRenderer;
    blendiny::Render::TreeRenderer treeRenderer;
    blendiny::Render::WaterRenderer waterRenderer {samplesPerPixel};
    double waterSeconds = 0.0;
    blendiny::Render::RoofDetailRenderer roofDetailRenderer {samplesPerPixel};
    blendiny::Render::ScreenRenderer screenRenderer {samplesPerPixel};
    blendiny::Render::RodRenderer rodRenderer {samplesPerPixel};
    blendiny::Render::CarRenderer carRenderer {samplesPerPixel};
    blendiny::Render::SignalRenderer signalRenderer {samplesPerPixel};
    blendiny::Render::StreetObjectRenderer furnitureRenderer {samplesPerPixel};
    blendiny::Render::ShadowCaster shadowCaster;
    EACPModels::Blocks::ShadowFilter shadowFilter =
        blendiny::Render::cityShadowSettings().filter;
    blendiny::Render::SkyDome sky {samplesPerPixel};
    blendiny::Render::SceneTarget scene {samplesPerPixel,
                                         blendiny::Render::Lens::on};

    blendiny::Render::FadingBakedLight bakedLight;

    blendiny::World::Terrain terrain = blendiny::World::Terrain::embedded();
    blendiny::View::Player player;
    blendiny::View::Driver driver;
    std::optional<blendiny::View::CarView> firstCarView;
    CarBody carBody;
    CityTraffic traffic;
    bool hasTraffic = true;
    blendiny::Render::PeopleRenderer peopleRenderer {samplesPerPixel};
    CityPeople people;
    bool hasPeople = true;

    eacp::Graphics::Window* window = nullptr;
    eacp::Graphics::GameInput* input = nullptr;
    std::optional<CitySound> sound;

    CreditsScreen credits;

    // Made when they are first shown.
    std::optional<CreditsRenderer> creditsRenderer;

    float pendingSpeedSteps = 0.f;
    double recordingMilliseconds = 0.0;
    double lastLogTime = 0.0;
    int framesSinceLog = 0;

    // Last, so that it finishes before anything it uses is gone.
    eacp::Threads::TaskGroup backgroundLoading;
};
