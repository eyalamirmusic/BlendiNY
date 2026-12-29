#include "CarRenderer.h"

#include "RoofDetailRenderer.h"
#include "SceneTarget.h"

#include <algorithm>
#include <functional>

namespace blendiny::Render
{
using namespace EACPModels::Blocks;
using eacp::GPU::BufferUsage;

namespace
{
// Of the longest and tallest vehicle, with its sign and on the steepest road.
Bounds boundsOf(const CarInstance& car)
{
    constexpr auto reach = 4.f;
    constexpr auto below = 0.8f;
    constexpr auto above = 4.3f;

    return {car.position - Vec3 {reach, below, reach},
            car.position + Vec3 {reach, above, reach}};
}

CarInstance tooFarToBeDrawn(CarInstance car)
{
    constexpr auto farBelowTheCity = -1000.f * carFadeEnd;
    car.position.y = farBelowTheCity;
    return car;
}
} // namespace

CarRenderer::CarRenderer(int sampleCount)
    : CarRenderer(sampleCount, makeCarShapes(), makeCarDetailShapes())
{
}

CarRenderer::CarRenderer(int sampleCount,
                         const CarShapes& plainShapes,
                         const CarDetailShapes& detailedShapes)
    : plain {eacp::GPU::Device::shared().makeBuffer(plainShapes.vertices,
                                                    BufferUsage::Storage),
             eacp::GPU::Device::shared().makeBuffer(plainShapes.indices,
                                                    BufferUsage::Index),
             plainShapes.verticesPerShell}
    , detailed {eacp::GPU::Device::shared().makeBuffer(detailedShapes.vertices,
                                                       BufferUsage::Storage),
                eacp::GPU::Device::shared().makeBuffer(detailedShapes.indices,
                                                       BufferUsage::Index),
                detailedShapes.verticesPerShell}
    , glassVertices(eacp::GPU::Device::shared().makeBuffer(
          detailedShapes.glassVertices, BufferUsage::Storage))
    , glassVerticesPerShell(detailedShapes.glassVerticesPerShell)
    , plainIndexCount(plainShapes.indices.size())
    , detailedIndexRuns(detailedShapes.indexRuns)
{
    setLight(lightAt({}, 0.f));

    auto descriptor = eacp::GPU::RenderPipelineDescriptor {};
    descriptor.colorFormat = eacp::GPU::pixelFormatFor(SceneTarget::format);
    descriptor.sampleCount = sampleCount;
    descriptor.depth = true;
    descriptor.depthCompare = eacp::GPU::DepthCompare::Greater;
    descriptor.cullMode = eacp::GPU::CullMode::Back;
    descriptor.frontFace = eacp::GPU::Winding::CounterClockwise;

    shader.prepare(descriptor);

    descriptor.blendMode = eacp::GPU::BlendMode::AlphaBlend;
    descriptor.depthWrite = false;
    glassShader.prepare(descriptor);
}

void CarRenderer::setParkedCars(
    std::span<const std::span<const CarInstance>> newTiles)
{
    auto cars = eacp::Vector<CarInstance> {};
    tiles.clear();

    for (const auto& tileCars: newTiles)
    {
        if (tileCars.empty())
            continue;

        auto tile = Tile {
            .bounds = {}, .first = cars.size(), .count = (int) tileCars.size()};

        for (const auto& car: tileCars)
        {
            tile.bounds.include(boundsOf(car));
            cars.add(car);
        }

        tiles.add(tile);
    }

    parked.clear();
    parked.add(cars.data(), cars.size());
    missing.clear();
}

void CarRenderer::setMissingParkedCars(std::span<const int> numbers)
{
    if (std::ranges::equal(numbers, missing, {}, {}, &MissingCar::number))
        return;

    for (const auto& [number, car]: missing)
        parked.write(number, &car, 1);

    missing.clear();

    for (auto number: numbers)
        missing.add({.number = number, .car = parked[number]});

    for (const auto& [number, car]: missing)
    {
        const auto hidden = tooFarToBeDrawn(car);
        parked.write(number, &hidden, 1);
    }
}

void CarRenderer::setMovingCars(std::span<const CarInstance> cars)
{
    moving.clear();

    for (const auto& car: cars)
        moving.add(car);
}

void CarRenderer::setPlayerCar(const std::optional<CarInstance>& car,
                               CarVisibility visibility)
{
    playerCar = car;
    playerCarVisibility = visibility;
}

void CarRenderer::setEye(const Vec3& newEye)
{
    eye = newEye;
    shader.shapes.eye = newEye;
    glassShader.shapes.eye = newEye;
    caster.shapes.eye = newEye;
}

void CarRenderer::setLight(const Light& light)
{
    shader.light.set(light);
    glassShader.light.set(light);
}

void CarRenderer::setShadow(ShadowCaster& shadowCaster)
{
    shader.shadow.set(shadowCaster);
    glassShader.shadow.set(shadowCaster);
}

void CarRenderer::draw(eacp::GPU::RenderPass& pass, const Mat4& viewProjection)
{
    const auto frustum =
        Frustum::fromViewProjection(viewProjection, FrustumPlanes::SidesNearAndFar);

    shader.viewProjection = viewProjection;
    pass.setPipeline(shader.pipeline());
    shader.bindTextures(pass);

    drawn = drawCars(pass,
                     frustum,
                     shader,
                     playerCarVisibility == CarVisibility::Seen,
                     WindowsInBodies::LeftOut);
}

void CarRenderer::drawGlass(eacp::GPU::RenderPass& pass, const Mat4& viewProjection)
{
    farthestFirst.clear();

    for (const auto& cars: detailedInView)
        farthestFirst.addFrom(cars);

    if (farthestFirst.empty())
        return;

    std::ranges::sort(farthestFirst,
                      std::greater {},
                      [this](const CarInstance& car)
                      { return length(car.position - eye); });

    glassShader.viewProjection = viewProjection;
    glassShader.shapes.setBody(CarBodyKind::Detailed, glassVerticesPerShell);

    pass.setPipeline(glassShader.pipeline());
    glassShader.bindTextures(pass);
    pass.setUniforms(glassShader);
    pass.setVertexStorageBuffer(glassVertices, glassShader.shapes.vertices.slot);

    const auto bytes =
        (std::int64_t) farthestFirst.size() * (std::int64_t) sizeof(CarInstance);
    pass.setVertexBuffer(instanceBuffers.write(farthestFirst.data(), bytes),
                         carInstanceSlot);
    pass.drawInstanced(glassVerticesPerShell, farthestFirst.size());

    ++drawn.drawCalls;
    drawn.triangles +=
        (std::int64_t) glassVerticesPerShell / 3 * farthestFirst.size();
}

void CarRenderer::prepareToCast(const eacp::GPU::RenderPipelineDescriptor& pipeline)
{
    caster.prepare(pipeline);
}

void CarRenderer::cast(ShadowCascadePass& cascade)
{
    if (cascade.texelSize > largestCarShadowTexel)
        return;

    caster.lightViewProjection = cascade.lightViewProjection;
    cascade.pass.setPipeline(caster.pipeline());

    const auto counts = drawCars(
        cascade.pass, cascade.frustum, caster, true, WindowsInBodies::Included);
    cascade.counts.meshes += counts.drawCalls;
    cascade.counts.triangles += counts.triangles;
}

template <typename Shader>
CarDrawCounts CarRenderer::drawCars(eacp::GPU::RenderPass& pass,
                                    const Frustum& frustum,
                                    Shader& shaderToUse,
                                    bool drawsPlayerCar,
                                    WindowsInBodies windows)
{
    const auto useBody = [&](CarBodyKind kind, const Shapes& shapes)
    {
        shaderToUse.shapes.setBody(kind, shapes.verticesPerShell);
        pass.setUniforms(shaderToUse);
        pass.setVertexStorageBuffer(shapes.vertices,
                                    shaderToUse.shapes.vertices.slot);
    };

    auto counts = CarDrawCounts {};
    collectMoving(frustum, drawsPlayerCar);
    collectDetailed(frustum);

    useBody(CarBodyKind::Detailed, detailed);
    drawDetailed(pass, counts, windows);

    useBody(CarBodyKind::Plain, plain);
    drawMoving(pass, counts);
    drawParked(pass, frustum, counts);

    return counts;
}

void CarRenderer::collectMoving(const Frustum& frustum, bool includesPlayerCar)
{
    movingInView.clear();

    const auto addInView = [&](const CarInstance& car)
    {
        if (length(car.position - eye) < carFadeEnd
            && frustum.containsBox(boundsOf(car)))
            movingInView.add(car);
    };

    for (const auto& car: moving)
        addInView(car);

    if (playerCar && includesPlayerCar)
        addInView(*playerCar);
}

void CarRenderer::collectDetailed(const Frustum& frustum)
{
    for (auto& cars: detailedInView)
        cars.clear();

    const auto addClose = [&](const CarInstance& car)
    {
        if (length(car.position - eye) >= carDetailEnd)
            return;

        const auto shell = (Traffic::VehicleShell) (car.anglesAndState.values[3]
                                                    & CarState::shellBits);
        detailedInView[(int) formOf(shell)].add(car);
    };

    for (const auto& car: movingInView)
        addClose(car);

    for (const auto& tile: tiles)
    {
        if (!isCloserThan(carDetailEnd, tile.bounds, eye)
            || !frustum.containsBox(tile.bounds))
            continue;

        for (auto number = tile.first; number < tile.first + tile.count; ++number)
            if (frustum.containsBox(boundsOf(parked[number])))
                addClose(parked[number]);
    }
}

void CarRenderer::drawDetailed(eacp::GPU::RenderPass& pass,
                               CarDrawCounts& counts,
                               WindowsInBodies windows)
{
    for (auto form = 0; form < numCarForms; ++form)
    {
        const auto& cars = detailedInView[form];

        if (cars.empty())
            continue;

        const auto& run = detailedIndexRuns[form];
        const auto indexCount =
            windows == WindowsInBodies::Included ? run.count : run.opaqueCount;
        const auto bytes =
            (std::int64_t) cars.size() * (std::int64_t) sizeof(CarInstance);

        pass.setVertexBuffer(instanceBuffers.write(cars.data(), bytes),
                             carInstanceSlot);
        pass.drawIndexedInstanced(detailed.indices,
                                  indexCount,
                                  cars.size(),
                                  eacp::GPU::IndexFormat::UInt32,
                                  run.first);

        ++counts.drawCalls;
        counts.detailedCars += cars.size();
        counts.triangles += (std::int64_t) indexCount / 3 * cars.size();
    }
}

void CarRenderer::drawMoving(eacp::GPU::RenderPass& pass, CarDrawCounts& counts)
{
    if (movingInView.empty())
        return;

    const auto bytes =
        (std::int64_t) movingInView.size() * (std::int64_t) sizeof(CarInstance);

    pass.setVertexBuffer(instanceBuffers.write(movingInView.data(), bytes),
                         carInstanceSlot);
    drawRun(pass, 0, movingInView.size(), counts);
    counts.movingCars = movingInView.size();
}

void CarRenderer::drawParked(eacp::GPU::RenderPass& pass,
                             const Frustum& frustum,
                             CarDrawCounts& counts)
{
    const auto* buffer = parked.sync();

    if (buffer == nullptr || !buffer->isValid())
        return;

    pass.setVertexBuffer(*buffer, carInstanceSlot);
    auto joinedFirst = 0;
    auto joinedCount = 0;

    for (const auto& tile: tiles)
    {
        if (!isCloserThan(carFadeEnd, tile.bounds, eye)
            || !frustum.containsBox(tile.bounds))
            continue;

        ++counts.parkedTiles;
        counts.parkedCars += tile.count;

        if (tile.first != joinedFirst + joinedCount)
        {
            drawRun(pass, joinedFirst, joinedCount, counts);
            joinedFirst = tile.first;
            joinedCount = 0;
        }

        joinedCount += tile.count;
    }

    drawRun(pass, joinedFirst, joinedCount, counts);
}

void CarRenderer::drawRun(eacp::GPU::RenderPass& pass,
                          int first,
                          int count,
                          CarDrawCounts& counts) const
{
    if (count == 0)
        return;

    pass.drawIndexedInstanced(plain.indices,
                              plainIndexCount,
                              count,
                              eacp::GPU::IndexFormat::UInt32,
                              0,
                              first);

    ++counts.drawCalls;
    counts.triangles += (std::int64_t) plainIndexCount / 3 * count;
}

std::int64_t CarRenderer::gpuBytes() const
{
    const auto parkedBytes =
        (std::int64_t) parked.size() * (std::int64_t) sizeof(CarInstance);

    return plain.vertices.size() + plain.indices.size() + detailed.vertices.size()
           + detailed.indices.size() + glassVertices.size()
           + parkedBytes * parked.framesInFlight;
}
} // namespace blendiny::Render
