#pragma once

#include "Landmark.h"

// Closed parts of gilded bronze, in metres around a landmark's solids' axis. The
// shapes are from districts/rockefeller.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks::GoldCasting
{
using eacp::Maths::Vec3;

inline constexpr auto gold = Shapes::SrgbColour {0xe1, 0xab, 0x4b};

// An ellipse across a limb's path.
struct Section
{
    Vec3 middle {};
    float width = 0.f;

    // As wide without one.
    float depth = 0.f;
};

// Through the sections in order, never along z.
Loft limb(const eacp::Vector<Section>& sections, int sides);

// An ellipsoid that reaches a little beyond both ends.
struct Lump
{
    Vec3 from {};
    Vec3 to {};
    float width = 0.f;
    float depth = 0.f;
};

Loft lump(const Lump& shape);

void addGold(eacp::Vector<Solid>& solids, Loft loft);
} // namespace blendiny::Landmarks::GoldCasting
