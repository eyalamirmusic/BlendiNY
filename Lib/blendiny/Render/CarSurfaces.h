#pragma once

#include "CarGlass.h"
#include "CarShapes.h"

#include <functional>

namespace blendiny::Render
{
struct CarFinish
{
    CarPart part = CarPart::Paint;

    // sRGB, as 0xRRGGBB.
    std::uint32_t colour = 0xffffffu;
};

constexpr CarFinish carTrim(std::uint32_t colour)
{
    return {CarPart::Trim, colour};
}

// In the car's space, in metres from the middle of the ground below it.
constexpr Vec3 carPoint(float forward, float right, float up)
{
    return {right, up, -forward};
}

// Appends curved pieces to the vertices of one shell. Shells that add the same
// pieces in the same order can share their indices.
class CarSurfaces
{
public:
    // From two shares, both from 0 to 1, to a place. For CarPart::Glass, the second
    // has to go up.
    using Surface = std::function<Vec3(float, float)>;
    using NormalAt = std::function<Vec3(const Vec3&)>;

    enum class Indices
    {
        Skipped,
        Added
    };

    CarSurfaces(eacp::Vector<CarVertex>& verticesToUse,
                eacp::Vector<std::uint32_t>& indicesToUse,
                Indices indicesToAdd);

    // That many quads each way, seen from the side that `outwards` points to.
    // `normalAt` may give any length and sign. Without it, normals follow the surface.
    void addGrid(const CarFinish& finish,
                 int along,
                 int across,
                 const Vec3& outwards,
                 const Surface& surface,
                 const NormalAt& normalAt = {});

    void addBox(const CarFinish& finish, const Vec3& middle, const Vec3& size);

    // What the vertices of wheels turn around, for all that follows.
    void setAxle(const Vec3& newAxle) { axle = newAxle; }

    // Of windows behind rearCarGlassStart, for all that follows.
    void setRearGlassTint(float newTint) { rearGlassTint = newTint; }

    int vertexCount() const { return vertices.size() - firstVertex; }

private:
    void addVertex(const CarFinish& finish,
                   const Vec3& position,
                   const Vec3& unitNormal,
                   float glassTint,
                   const Vec3& axleOrPlaceOnPane);

    eacp::Vector<CarVertex>& vertices;
    eacp::Vector<std::uint32_t>& indices;
    Indices wantedIndices;
    int firstVertex;
    Vec3 axle;
    float rearGlassTint = frontCarGlassTint;
};
} // namespace blendiny::Render
