#pragma once

#include "PersonBody.h"

#include <blendiny/Pedestrians/PersonColours.h>
#include <blendiny/Pedestrians/PersonSkeleton.h>

#include <span>

namespace blendiny::Render
{
// A level ellipse around a body part. Metres, in the rest pose at scale 1.
struct Ring
{
    float height = 0.f;
    float halfWidth = 0.f;
    float halfDepth = 0.f;

    // Ahead of the ankles.
    float ahead = 0.f;

    // How much it follows the second bone, from 0 to 1.
    float secondShare = 0.f;

    // To the body's left of the piece's own middle.
    float aside = 0.f;
};

using Rings = eacp::Vector<Ring>;

// Between two rings of the list, which must rise.
Ring ringAt(std::span<const Ring> rings, float height);

struct Bones
{
    explicit Bones(Pedestrians::Bone only)
        : Bones(only, only)
    {
    }

    Bones(Pedestrians::Bone firstToUse, Pedestrians::Bone secondToUse)
        : first(firstToUse)
        , second(secondToUse)
    {
    }

    Pedestrians::Bone first;
    Pedestrians::Bone second;
};

struct Piece
{
    Pedestrians::PersonPart part = Pedestrians::PersonPart::Top;
    Bones bones;
    int sides = 8;

    // The middle's distance to the body's left, at the first and last ring.
    float sideAtFirst = 0.f;
    float sideAtLast = 0.f;

    // From 0, a box, to 1, an ellipse.
    float roundness = 1.f;

    // Below the hips it follows PersonHem's bones instead.
    bool hasHem = false;
};

// Joins closed pieces to one body. At PersonDetail::Far it leaves out the sides and
// rings that make little difference.
class PersonPieces
{
public:
    explicit PersonPieces(PersonDetail detailToUse);

    // The rings must rise. The sides are smooth and the ends flat.
    void add(const Piece& piece, std::span<const Ring> rings);

    PersonBody build() const;

private:
    void addRings(const Piece& piece, std::span<const Ring> rings);
    std::uint32_t
        addVertex(const Piece& piece, const Ring& ring, const Vec3& offset);
    void addTriangle(std::uint32_t a, std::uint32_t b, std::uint32_t c);
    void addEnd(std::uint32_t middle, std::uint32_t b, std::uint32_t c);
    Vec3 addIndices(std::uint32_t a, std::uint32_t b, std::uint32_t c);

    PersonDetail detail;
    PersonBody body;

    // The sum of the triangles at each vertex, by their size.
    eacp::Vector<Vec3> normals;
};
} // namespace blendiny::Render
