#pragma once

#include "LibertySculpt.h"

namespace blendiny::Landmarks
{
// The places are from districts/liberty.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace LibertyFigure
{
// The top of the pedestal, where the statue's own heights start.
constexpr auto foot = 46.94f;

constexpr auto body = LibertySculpt::Sculptor::Place {{0.f, foot, 0.f}};

// For the face, the hair and the crown.
constexpr auto head =
    LibertySculpt::Sculptor::Place {{-0.71f, foot, -0.08f}, -0.128f};

// On the torch's axis.
constexpr auto torch = LibertySculpt::Sculptor::Place {{-7.74f, foot, 4.87f}};

// Where the arms start, inside the mantle. The torch is in the arm to the left of
// someone who looks at its face.
constexpr auto torchShoulder = LibertySculpt::roundAt(-3.5f, 25.84f, 0.33f, 1.73f);
constexpr auto tabletShoulder = LibertySculpt::roundAt(2.02f, 26.22f, -0.36f, 1.48f);
} // namespace LibertyFigure

// Adds the Statue of Liberty, on top of its pedestal. The solids' axis has to be the
// statue's, and the landmark's front its front.
void addLibertyFigure(Landmark& landmark);

// The part of it above the neck, without the crown.
void addLibertyHead(Landmark& landmark);

void addLibertyCrown(Landmark& landmark);

// Each with the arm that holds it.
void addLibertyTorch(Landmark& landmark);
void addLibertyTablet(Landmark& landmark);
} // namespace blendiny::Landmarks
