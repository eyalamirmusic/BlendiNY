#pragma once

#include "Mesh.h"

#include <blendiny/Pedestrians/Outfit.h>

namespace blendiny::Render
{
// In the rest pose of Pedestrians::PersonSkeleton, in metres at scale 1.
struct PersonVertex
{
    Vec3 position;

    // Octahedral: packedNormal().
    eacp::GPU::SNorm16x2 normal;

    // The meanings that PersonSkin names.
    eacp::GPU::UInt8x4 skin;
};

static_assert(sizeof(PersonVertex) == 20);

// Which of PersonVertex::skin is which.
namespace PersonSkin
{
// Pedestrians::Bone.
constexpr auto firstBone = 0;
constexpr auto secondBone = 1;

// How much the vertex follows the second bone, out of wholeShare.
constexpr auto secondShare = 2;

// Pedestrians::PersonPart, which gives the colour.
constexpr auto part = 3;

constexpr auto wholeShare = 255;
} // namespace PersonSkin

enum class PersonDetail
{
    Close,
    Far
};

constexpr auto numPersonDetails = 2;

struct PersonBodyKind
{
    static constexpr PersonBodyKind at(int index)
    {
        return {(Pedestrians::Outfit) (index / numPersonDetails),
                (PersonDetail) (index % numPersonDetails)};
    }

    constexpr int index() const
    {
        return (int) outfit * numPersonDetails + (int) detail;
    }

    Pedestrians::Outfit outfit = Pedestrians::Outfit::CapAndJacket;
    PersonDetail detail = PersonDetail::Close;
};

constexpr auto numPersonBodies = Pedestrians::numOutfits * numPersonDetails;

// Shared by everyone in the same outfit, and dressed in it.
struct PersonBody
{
    eacp::Vector<PersonVertex> vertices;

    // Counter-clockwise seen from outside.
    eacp::Vector<std::uint32_t> indices;
};

// Touches no GPU.
PersonBody makePersonBody(PersonBodyKind kind);
} // namespace blendiny::Render
