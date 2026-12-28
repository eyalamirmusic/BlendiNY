#pragma once

#include "LibertySculpt.h"

// The two lions of the New York Public Library, in metres above the pedestal's top.
// z is towards Fifth Avenue and x uptown. From districts/librarySculpture.js in
// Blendi's Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks::LionCarving
{
using LibertySculpt::Vec3;

inline constexpr auto roseMarble = Shapes::SrgbColour {0xd6, 0xc0, 0xaf};

// Its middle, its half width and its half depth, which is as wide without one.
using LockPoint = LibertySculpt::PathPoint;
using LockPath = LibertySculpt::Table<5>;

// How far forward it is, its half width, its bottom, its top and its middle.
using Sections = LibertySculpt::Table<5>;

// Tables are written for the uptown side. A side of -1 mirrors them.
LockPath lockOnSide(LockPath path, float side, float middle = 0.f);
Sections sectionsOnSide(Sections sections, float side, float middle = 0.f);

struct Finish
{
    int sides = 6;
    float light = 1.f;

    // Rows of the surface for each row of the table.
    int rowsPerStep = 1;

    // Ridges along a lock.
    int grooves = 0;
};

struct Lump
{
    Vec3 middle {};
    Vec3 radii {};
    float light = 1.f;

    // Radians from upright towards uptown.
    float tilt = 0.f;
};

// Adds closed parts to one of the lions.
struct Carver
{
    void addSections(const Sections& sections, const Finish& finish);
    void addLock(const LockPath& path, const Finish& finish);
    void addLump(const Lump& lump);

    void addPoint(Loft& loft, const Vec3& point, float light) const;
    void add(Loft loft);

    Vec3 reshaped(Vec3 point) const;

    eacp::Vector<Solid>& solids;

    // 1 for the uptown lion and -1 for the other. Their faces and tails differ.
    float lion = 1.f;

    // From 0 to 1, how far the next parts are carried forward with the muzzle.
    float facial = 0.f;
};

void carveBody(Carver& carver);
void carveHead(Carver& carver);
void carveMane(Carver& carver);
} // namespace blendiny::Landmarks::LionCarving
