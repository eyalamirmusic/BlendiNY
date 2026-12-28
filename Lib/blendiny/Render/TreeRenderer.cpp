#include "TreeRenderer.h"

#include "SceneTarget.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <type_traits>
#include <utility>

namespace blendiny::Render
{
using namespace EACPModels::Blocks;

namespace
{
GpuMesh uploadedTemplate(const TreeTemplate& tree)
{
    return uploadMeshBytes(tree.vertices.data(),
                           (int) sizeof(TreeVertex),
                           tree.vertices.size(),
                           tree.indices,
                           {});
}

eacp::GPU::Texture uploadedImage(const LeafImage& image)
{
    const auto descriptor =
        eacp::GPU::TextureDescriptor {.width = image.size,
                                      .height = image.size,
                                      .format = eacp::GPU::TextureFormat::RG8Unorm,
                                      .mipLevels = image.numLevels};

    return eacp::GPU::Device::shared().makeTexture(descriptor, image.bytes.data());
}

std::int64_t bytesOf(const GpuMesh& mesh)
{
    return mesh.isValid() ? mesh.vertices->size() + mesh.indices->size() : 0;
}

eacp::Vector<TreeInstance> treesFrom(std::span<const std::byte> bytes)
{
    assert(bytes.size() % sizeof(TreeInstance) == 0);

    auto trees = eacp::Vector<TreeInstance> {};
    trees.resize((int) (bytes.size() / sizeof(TreeInstance)));

    if (!trees.empty())
        std::memcpy(trees.data(), bytes.data(), trees.size() * sizeof(TreeInstance));

    return trees;
}

float distanceToNearestPoint(const Bounds& bounds, const Vec3& eye)
{
    return length(max(min(eye, bounds.maximum), bounds.minimum) - eye);
}

float distanceToFarthestPoint(const Bounds& bounds, const Vec3& eye)
{
    const auto toMinimum = eye - bounds.minimum;
    const auto toMaximum = bounds.maximum - eye;
    return length(max(toMinimum, toMaximum));
}

CrownShape crownOf(const TreeTemplate& tree)
{
    auto radius = 0.f;
    auto leaves = Bounds {};

    for (const auto& [position, normal, shadeAndLeaf]: tree.vertices)
    {
        if (shadeAndLeaf.values[1] == 0)
            continue;

        radius = std::max(radius, std::hypot(position.x, position.z));
        leaves.include(position);
    }

    if (leaves.empty())
        return {};

    return {radius,
            0.5f * (leaves.minimum.y + leaves.maximum.y),
            0.5f * (leaves.maximum.y - leaves.minimum.y)};
}
} // namespace

std::uint32_t TreeTemplate::addVertex(const Vec3& position,
                                      const Vec3& unitNormal,
                                      float shade,
                                      bool isLeaf,
                                      const eacp::Maths::Vec2& place)
{
    const auto index = (std::uint32_t) vertices.size();
    const auto leafShare = isLeaf ? 1.f : 0.f;

    vertices.add(
        {position,
         packedNormal(unitNormal),
         eacp::GPU::UNorm8x4::fromFloats(shade, leafShare, place.x, place.y)});

    return index;
}

std::optional<TreeDetail> treeShadowDetail(float texelSize)
{
    if (texelSize <= largestNearTreeShadowTexel)
        return TreeDetail::Near;

    if (texelSize <= largestTreeShadowTexel)
        return TreeDetail::Far;

    return {};
}

const GpuMesh& TreeRenderer::Form::meshFor(TreeDetail detail) const
{
    if (detail == TreeDetail::Close)
        return closeMesh;

    return detail == TreeDetail::Near ? nearMesh : farMesh;
}

Bounds TreeRenderer::Form::boundsOf(const TreeInstance& tree) const
{
    const auto reach = radius * std::max(tree.scale.x, tree.scale.z);

    return {tree.position + Vec3 {-reach, lowest * tree.scale.y, -reach},
            tree.position + Vec3 {reach, highest * tree.scale.y, reach}};
}

TreeRenderer::TreeRenderer(int sampleCount, std::span<const TreeForm> formsToUse)
    : shader(TreeLeaves::Solid, sampleCount)
    , cardShader(TreeLeaves::Cards, sampleCount)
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

    descriptor.cullMode = eacp::GPU::CullMode::None;
    cardShader.prepare(descriptor);

    for (const auto& form: formsToUse)
        forms.add(uploadedForm(form));

    closeTrees.resize(forms.size());
}

TreeRenderer::Form TreeRenderer::uploadedForm(const TreeForm& form)
{
    auto uploaded = Form {.nearMesh = uploadedTemplate(form.nearTemplate),
                          .farMesh = uploadedTemplate(form.farTemplate),
                          .crown = crownOf(form.nearTemplate)};

    if (!form.closeTemplate.indices.empty())
    {
        uploaded.closeMesh = uploadedTemplate(form.closeTemplate);
        uploaded.leafImage = uploadedImage(form.leafImage);
        uploaded.leafImageBytes = form.leafImage.bytes.size();
    }

    for (const auto* tree:
         {&form.nearTemplate, &form.farTemplate, &form.closeTemplate})
    {
        for (const auto& [position, normal, shadeAndLeaf]: tree->vertices)
        {
            uploaded.radius =
                std::max(uploaded.radius, std::hypot(position.x, position.z));
            uploaded.lowest = std::min(uploaded.lowest, position.y);
            uploaded.highest = std::max(uploaded.highest, position.y);
        }
    }

    return uploaded;
}

void TreeRenderer::setTiles(std::span<const std::span<const std::byte>> newTiles)
{
    auto treesOfForm = eacp::Vector<eacp::Vector<TreeInstance>> {};
    treesOfForm.resize(forms.size());
    tiles.clear();

    for (const auto& bytes: newTiles)
    {
        auto tile = Tile {};

        for (const auto& ofForm: treesOfForm)
            tile.runs.add({ofForm.size(), 0});

        for (const auto& tree: treesFrom(bytes))
        {
            assert(tree.form() >= 0 && tree.form() < forms.size());

            treesOfForm[tree.form()].add(tree);
            ++tile.runs[tree.form()].count;
            tile.bounds.include(forms[tree.form()].boundsOf(tree));
        }

        if (!tile.bounds.empty())
            tiles.add(std::move(tile));
    }

    trees.clear();

    for (auto form = 0; form < forms.size(); ++form)
    {
        for (auto& tile: tiles)
            tile.runs[form].first += trees.size();

        for (const auto& tree: treesOfForm[form])
            trees.add(tree);
    }

    instances.reset();

    if (!trees.empty())
        instances = eacp::GPU::Device::shared().makeBuffer(trees);
}

void TreeRenderer::draw(eacp::GPU::RenderPass& pass,
                        const Mat4& viewProjection,
                        const Vec3& eye)
{
    drawn = {};
    findTilesInView(viewProjection, eye);

    if (drawn.tiles == 0 || !instances->isValid())
        return;

    shader.viewProjection = viewProjection;
    shader.eye = eye;
    pass.setPipeline(shader.pipeline());
    pass.setVertexBuffer(*instances, treeInstanceSlot);

    drawDetail(pass, TreeDetail::Near, nearTiles);
    drawDetail(pass, TreeDetail::Far, farTiles);
    drawClose(pass, viewProjection, eye);
}

void TreeRenderer::findTilesInView(const Mat4& viewProjection, const Vec3& eye)
{
    const auto frustum =
        Frustum::fromViewProjection(viewProjection, FrustumPlanes::SidesNearAndFar);

    nearTiles.clear();
    farTiles.clear();

    for (auto index = 0; index < tiles.size(); ++index)
    {
        const auto& bounds = tiles[index].bounds;

        if (!frustum.containsBox(bounds))
            continue;

        ++drawn.tiles;

        if (distanceToNearestPoint(bounds, eye) <= farthestTreeChange)
            nearTiles.add(index);

        if (distanceToFarthestPoint(bounds, eye) >= nearestTreeChange)
            farTiles.add(index);
    }
}

void TreeRenderer::drawDetail(eacp::GPU::RenderPass& pass,
                              TreeDetail detail,
                              const eacp::Vector<int>& tileIndices)
{
    if (tileIndices.empty())
        return;

    shader.setDetail(detail);
    shader.bindTextures(pass);

    const auto counts =
        drawTiles(pass,
                  detail,
                  tileIndices,
                  [&](const Form& form)
                  {
                      shader.setForm(form.crown, form.hasCloseTemplate());
                      pass.setUniforms(shader);
                  });
    auto& numDrawn = detail == TreeDetail::Near ? drawn.nearTrees : drawn.farTrees;
    numDrawn += counts.trees;
    drawn.drawCalls += counts.drawCalls;
    drawn.triangles += counts.triangles;
}

void TreeRenderer::drawClose(eacp::GPU::RenderPass& pass,
                             const Mat4& viewProjection,
                             const Vec3& eye)
{
    collectClose(
        Frustum::fromViewProjection(viewProjection, FrustumPlanes::SidesNearAndFar),
        nearTiles,
        [&](const TreeInstance& tree)
        {
            const auto end = closeTreeChangeStart(tree) + closeTreeChangeLength;
            return length(tree.position - eye) < end;
        });

    cardShader.viewProjection = viewProjection;
    cardShader.eye = eye;

    const auto counts = drawCollected(pass, cardShader);
    drawn.closeTrees = counts.trees;
    drawn.drawCalls += counts.drawCalls;
    drawn.triangles += counts.triangles;
}

template <typename IsClose>
void TreeRenderer::collectClose(const Frustum& frustum,
                                const eacp::Vector<int>& tileIndices,
                                const IsClose& isClose)
{
    for (auto form = 0; form < forms.size(); ++form)
    {
        closeTrees[form].clear();

        if (!forms[form].hasCloseTemplate())
            continue;

        for (auto index: tileIndices)
        {
            const auto& run = tiles[index].runs[form];

            for (auto number = run.first; number < run.first + run.count; ++number)
                if (isClose(trees[number])
                    && frustum.containsBox(forms[form].boundsOf(trees[number])))
                    closeTrees[form].add(trees[number]);
        }
    }
}

template <typename Shader>
TreeRenderer::RunCounts TreeRenderer::drawCollected(eacp::GPU::RenderPass& pass,
                                                    Shader& shaderToUse)
{
    auto counts = RunCounts {};

    for (auto index = 0; index < forms.size(); ++index)
    {
        const auto& form = forms[index];
        const auto& collected = closeTrees[index];

        if (collected.empty() || !form.leafImage->isValid())
            continue;

        if (counts.drawCalls == 0)
            pass.setPipeline(shaderToUse.pipeline());

        if constexpr (std::is_same_v<Shader, TreeShader>)
            shaderToUse.setForm(form.crown, true);

        shaderToUse.leafImage = *form.leafImage;
        pass.setUniforms(shaderToUse);
        shaderToUse.bindTextures(pass);
        pass.setVertexBuffer(*form.closeMesh.vertices);
        pass.setVertexBuffer(
            closeInstances.write(collected.data(),
                                 (std::int64_t) collected.size()
                                     * (std::int64_t) sizeof(TreeInstance)),
            treeInstanceSlot);

        drawRun(pass, form.closeMesh, {0, collected.size()}, counts);
        counts.trees += collected.size();
    }

    return counts;
}

void TreeRenderer::setShadow(ShadowCaster& shadowCaster)
{
    shader.shadow.set(shadowCaster);
    cardShader.shadow.set(shadowCaster);
}

void TreeRenderer::prepareToCast(const eacp::GPU::RenderPipelineDescriptor& pipeline)
{
    caster.prepare(pipeline);

    auto seenFromBothSides = pipeline;
    seenFromBothSides.cullMode = eacp::GPU::CullMode::None;
    cardCaster.prepare(seenFromBothSides);
}

void TreeRenderer::cast(ShadowCascadePass& cascade)
{
    const auto detail = treeShadowDetail(cascade.texelSize);

    if (!detail || !instances.has_value() || !instances->isValid())
        return;

    castingTiles.clear();

    for (auto index = 0; index < tiles.size(); ++index)
        if (cascade.frustum.containsBox(tiles[index].bounds))
            castingTiles.add(index);

    if (castingTiles.empty())
        return;

    const auto showsCards = detail == TreeDetail::Near && shadowEye.has_value();

    caster.lightViewProjection = cascade.lightViewProjection;
    caster.eye = shadowEye.value_or(Vec3 {});
    cascade.pass.setPipeline(caster.pipeline());
    cascade.pass.setVertexBuffer(*instances, treeInstanceSlot);

    const auto count = [&](const RunCounts& counts)
    {
        cascade.counts.meshes += counts.drawCalls;
        cascade.counts.triangles += counts.triangles;
    };

    count(drawTiles(cascade.pass,
                    *detail,
                    castingTiles,
                    [&](const Form& form)
                    {
                        caster.leavesOutClose =
                            showsCards && form.hasCloseTemplate() ? 1.f : 0.f;
                        cascade.pass.setUniforms(caster);
                    }));

    if (!showsCards)
        return;

    collectClose(cascade.frustum,
                 castingTiles,
                 [&](const TreeInstance& tree)
                 { return castsCloseShadow(tree, *shadowEye); });
    cardCaster.lightViewProjection = cascade.lightViewProjection;
    count(drawCollected(cascade.pass, cardCaster));
}

template <typename UseForm>
TreeRenderer::RunCounts TreeRenderer::drawTiles(eacp::GPU::RenderPass& pass,
                                                TreeDetail detail,
                                                const eacp::Vector<int>& tileIndices,
                                                const UseForm& useForm) const
{
    auto counts = RunCounts {};

    for (auto form = 0; form < forms.size(); ++form)
    {
        const auto& mesh = forms[form].meshFor(detail);

        if (!mesh.isValid())
            continue;

        useForm(forms[form]);
        pass.setVertexBuffer(*mesh.vertices);
        auto joined = Run {};

        for (auto index: tileIndices)
        {
            const auto& run = tiles[index].runs[form];
            counts.trees += run.count;

            if (run.first != joined.first + joined.count)
            {
                drawRun(pass, mesh, joined, counts);
                joined = {run.first, 0};
            }

            joined.count += run.count;
        }

        drawRun(pass, mesh, joined, counts);
    }

    return counts;
}

void TreeRenderer::drawRun(eacp::GPU::RenderPass& pass,
                           const GpuMesh& mesh,
                           const Run& run,
                           RunCounts& counts)
{
    if (run.count == 0)
        return;

    pass.drawIndexedInstanced(
        *mesh.indices, mesh.indexCount, run.count, mesh.indexFormat, 0, run.first);

    ++counts.drawCalls;
    counts.triangles += (std::int64_t) mesh.indexCount / 3 * run.count;
}

void TreeRenderer::setLight(const Light& light)
{
    shader.light.set(light);
    cardShader.light.set(light);
}

std::int64_t TreeRenderer::gpuBytes() const
{
    auto bytes = closeInstances.bytesReserved()
                 + (instances.has_value() ? instances->size() : 0);

    for (const auto& form: forms)
        bytes += bytesOf(form.nearMesh) + bytesOf(form.farMesh)
                 + bytesOf(form.closeMesh) + form.leafImageBytes;

    return bytes;
}
} // namespace blendiny::Render
