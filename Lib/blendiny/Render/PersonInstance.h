#pragma once

#include "PersonBody.h"

#include <blendiny/Pedestrians/PersonPose.h>

#include <eacp/GPU/Codegen/PackedVertex.h>

#include <cstdint>

namespace blendiny::Render
{
using eacp::Maths::Vec3;

// People are whole up to the first distance, then dissolve until the second, in
// metres from the eye. None is drawn beyond.
inline constexpr auto personFadeStart = 107.f;
inline constexpr auto personFadeEnd = 123.f;

// Metres from the eye to the upright line through a person. They dissolve from the
// first distance to the second, so that the viewer never sees the inside of a body.
inline constexpr auto personNearFadeStart = 0.75f;
inline constexpr auto personNearFadeEnd = 0.38f;

// Metres from the eye. From here on people have PersonDetail::Far.
inline constexpr auto personFarStart = 16.f;

// One person as the GPU reads it, once for each pass that shows them.
struct PersonInstance
{
    // World metres, on the ground.
    Vec3 position;

    // Radians, as World's yaw.
    float heading = 0.f;

    // 1 while the person is whole, 0 when nothing is left.
    float shownShare = 1.f;

    // Of the person's bones and colours in PackedPeople; a whole number.
    float number = 0.f;
};

static_assert(sizeof(PersonInstance) == 24);

// The rows of a matrix from PersonBody's space to the space of a body that faces +z.
struct PersonBone
{
    static PersonBone from(const eacp::Maths::Mat4& matrix);

    eacp::Maths::Vec4 x;
    eacp::Maths::Vec4 y;
    eacp::Maths::Vec4 z;
};

static_assert(sizeof(PersonBone) == 48);

// Everything about the people of one frame that goes to the GPU. Touches no GPU.
struct PackedPeople
{
    void clear();

    // Leaves the person out when nothing of them is left to see from the eye.
    void add(const Pedestrians::PedestrianAppearance& person, const Vec3& eye);

    int size() const { return instances.size(); }

    eacp::Vector<PersonInstance> instances;

    // The body of each of the instances.
    eacp::Vector<PersonBodyKind> bodies;

    // Pedestrians::numBones for each person. A bag that is not carried collapses.
    eacp::Vector<PersonBone> bones;

    // Pedestrians::numPersonParts for each person: the square roots of linear
    // light, which spreads the steps as sRGB does. Alpha is unused.
    eacp::Vector<eacp::GPU::UNorm8x4> colours;
};
} // namespace blendiny::Render
