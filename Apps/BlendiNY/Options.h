#pragma once

#include <blendiny/Render/WallShader.h>
#include <blendiny/View/CarCamera.h>
#include <blendiny/View/FlyingCamera.h>

#include <eacp/Core/App/Args.h>

#include <optional>

struct Options
{
    // On foot, the eye before its exact standing place is known.
    blendiny::View::FlyingCamera camera() const;

    // When asked to, or in a window or a snapshot with no position given.
    bool startsOnFoot() const;

    // Empty to open a window.
    eacp::FilePath snapshot;

    bool measure = false;
    float measuredSeconds = 3.f;

    // Of snapshots and measured frames only.
    bool noShadows = false;

    // Shows the credits this many points from their top.
    std::optional<float> creditsScroll;

    bool noLens = false;

    bool noTraffic = false;
    bool noPeople = false;

    // Before a snapshot, and before each measured view. People walk as long.
    float trafficSeconds = 0.f;

    // Pixels, of the snapshot and of the measured frames.
    int width = 1920;
    int height = 1080;

    bool onFoot = false;

    // Starts in a car instead, near the standing place.
    std::optional<blendiny::View::CarView> carView;

    // World metres.
    std::optional<float> x;
    std::optional<float> y;
    std::optional<float> z;

    // Metres above the ground, in place of y.
    std::optional<float> eyeHeight;

    std::optional<float> yawDegrees;
    std::optional<float> pitchDegrees;
    std::optional<float> verticalFovDegrees;

    blendiny::Render::WallColours walls = blendiny::Render::WallColours::building;
};

// The exit code when the program should stop here.
std::optional<int> parseOptions(int argc, char* argv[], Options& options);
