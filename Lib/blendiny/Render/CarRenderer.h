#pragma once

#include "CarDetail.h"
#include "CarGlassShader.h"
#include "CarShader.h"
#include "ShadowCaster.h"

#include <eacp/GPU/Buffer/RetainedInstances.h>
#include <eacp/GPU/Buffer/StreamingBuffers.h>

#include <optional>
#include <span>

namespace blendiny::Render
{
struct CarDrawCounts
{
    int drawCalls = 0;

    int movingCars = 0;

    // Sent to the GPU, which drops those that are too far away.
    int parkedCars = 0;
    int parkedTiles = 0;

    // Of all these, those with the detailed body.
    int detailedCars = 0;

    std::int64_t triangles = 0;
};

// Metres. A shadow map with larger texels than this cannot show a car's shadow.
inline constexpr auto largestCarShadowTexel = 0.6f;

enum class CarVisibility
{
    Seen,

    // For the car that the viewer sits in.
    ShadowOnly
};

// Draws all cars, moving and parked, with a plain and a detailed body for each
// VehicleShell. Main thread only.
class CarRenderer final : public ShadowSource
{
public:
    // The sample count of the SceneTarget to draw into.
    explicit CarRenderer(int sampleCount);

    // Replaces every parked car and uploads them once. Tiles are culled whole, and
    // drawn in fewer calls when neighbours follow each other. The spans are not
    // needed afterwards.
    void setParkedCars(std::span<const std::span<const CarInstance>> tiles);

    // Leaves out the parked cars with these numbers, and shows all others again. They
    // count from 0 through all the tiles. Uploads only what has changed.
    void setMissingParkedCars(std::span<const int> numbers);

    // Replaces every moving car, for the next draw() and the shadows cast before
    // it. The span is not needed afterwards.
    void setMovingCars(std::span<const CarInstance> cars);

    // One more moving car, or none, which stays through setMovingCars().
    void setPlayerCar(const std::optional<CarInstance>& car,
                      CarVisibility visibility = CarVisibility::Seen);

    // Of the next draw(), and of the shadows cast before it.
    void setEye(const Vec3& newEye);

    // Of the next draw(). Until set, the light at street level.
    void setLight(const Light& light);

    // Of the next draw(), after the caster's own draw() in the same frame. Until
    // set, nothing is in shadow.
    void setShadow(ShadowCaster& caster);

    // The pass must come from SceneTarget::beginPass(), and the projection from
    // Mat4::perspectiveReversedZ. Moving cars take one draw call, and the detailed
    // bodies one more for each CarForm in view.
    void draw(eacp::GPU::RenderPass& pass, const Mat4& viewProjection);

    // The windows of the detailed bodies of the last draw(), in one call and with the
    // farthest car first. Everything opaque that can be behind them goes before.
    void drawGlass(eacp::GPU::RenderPass& pass, const Mat4& viewProjection);

    void prepareToCast(const eacp::GPU::RenderPipelineDescriptor& pipeline) override;
    void cast(ShadowCascadePass& cascade) override;

    // Of the last draw() and drawGlass(), without the shadows.
    const CarDrawCounts& lastDrawn() const { return drawn; }

    int parkedCarCount() const { return parked.size(); }

    // Without the buffers of the moving cars.
    std::int64_t gpuBytes() const;

private:
    struct Tile
    {
        Bounds bounds;
        int first = 0;
        int count = 0;
    };

    struct MissingCar
    {
        int number = 0;
        CarInstance car;
    };

    // The vertices and indices of one kind of body.
    struct Shapes
    {
        eacp::GPU::Buffer vertices;
        eacp::GPU::Buffer indices;
        int verticesPerShell = 0;
    };

    enum class WindowsInBodies
    {
        LeftOut,

        // As solid as the rest.
        Included
    };

    using CarsByForm = eacp::Array<eacp::Vector<CarInstance>, numCarForms>;

    CarRenderer(int sampleCount,
                const CarShapes& plainShapes,
                const CarDetailShapes& detailedShapes);

    // Moving and parked cars with either body, each with its own uniforms.
    template <typename Shader>
    CarDrawCounts drawCars(eacp::GPU::RenderPass& pass,
                           const EACPModels::Blocks::Frustum& frustum,
                           Shader& shaderToUse,
                           bool drawsPlayerCar,
                           WindowsInBodies windows);

    void collectMoving(const EACPModels::Blocks::Frustum& frustum,
                       bool includesPlayerCar);
    void collectDetailed(const EACPModels::Blocks::Frustum& frustum);
    void drawDetailed(eacp::GPU::RenderPass& pass,
                      CarDrawCounts& counts,
                      WindowsInBodies windows);
    void drawMoving(eacp::GPU::RenderPass& pass, CarDrawCounts& counts);
    void drawParked(eacp::GPU::RenderPass& pass,
                    const EACPModels::Blocks::Frustum& frustum,
                    CarDrawCounts& counts);
    void drawRun(eacp::GPU::RenderPass& pass,
                 int first,
                 int count,
                 CarDrawCounts& counts) const;

    CarShader shader;
    CarGlassShader glassShader;
    CarCasterShader caster;
    Shapes plain;
    Shapes detailed;
    eacp::GPU::Buffer glassVertices;
    int glassVerticesPerShell = 0;
    int plainIndexCount = 0;
    eacp::Array<CarDetailShapes::IndexRun, numCarForms> detailedIndexRuns;

    eacp::Vector<Tile> tiles;
    eacp::GPU::RetainedInstances<CarInstance> parked {
        eacp::GPU::BufferUsage::Vertex};
    eacp::Vector<MissingCar> missing;

    eacp::Vector<CarInstance> moving;
    std::optional<CarInstance> playerCar;
    CarVisibility playerCarVisibility = CarVisibility::Seen;

    eacp::Vector<CarInstance> movingInView;
    CarsByForm detailedInView;
    eacp::Vector<CarInstance> farthestFirst;
    eacp::GPU::StreamingBuffers instanceBuffers {eacp::GPU::BufferUsage::Vertex};

    Vec3 eye;
    CarDrawCounts drawn;
};
} // namespace blendiny::Render
