#include "Offscreen.h"

#include <blendiny/Render/ShadowCaster.h>

#include <EACPModelsBlocks/Program/ComposedProgram.h>
#include <EACPModelsBlocks/Shadows/CascadedShadowReceiver.h>

#include <cmath>
#include <limits>

using namespace nano;

namespace ShadowCasterTests
{
using namespace RenderTests;
using namespace blendiny::Render;
using namespace EACPModels::Blocks;
using EACPModels::SceneCamera;

namespace
{
constexpr auto shadowLengthPerHeight = 0.787f;
constexpr auto mapPixels = 256;
constexpr auto aspectRatio = 1.f;

const auto towardsSun = lightAt({}, 0.f).towardsSun;
const auto awayFromSun = normalize(Vec3 {-towardsSun.x, 0.f, -towardsSun.z});

Mesh towerAt(const Vec3& foot, float halfWidth, float height)
{
    auto mesh = boxAt({}, 1.f, Color::white());
    mesh.bounds = {};

    for (auto& vertex: mesh.vertices)
    {
        const auto corner = vertex.position;
        vertex.position = foot
                          + Vec3 {corner.x * halfWidth,
                                  (corner.y + 1.f) * 0.5f * height,
                                  corner.z * halfWidth};
        mesh.bounds.include(vertex.position);
    }

    return mesh;
}

Mesh groundAround(const Vec3& centre, float halfWidth)
{
    auto mesh = Mesh {};
    auto corner = [&](float x, float z)
    {
        return mesh.addVertex(
            centre + Vec3 {x, 0.f, z} * halfWidth, upwards, Color::white());
    };

    const auto southWest = corner(-1.f, 1.f);
    const auto southEast = corner(1.f, 1.f);
    const auto northEast = corner(1.f, -1.f);
    const auto northWest = corner(-1.f, -1.f);

    mesh.addTriangle(southWest, southEast, northEast);
    mesh.addTriangle(southWest, northEast, northWest);

    return mesh;
}

SceneCamera cameraAt(const Vec3& eye, const Vec3& direction, const Vec3& up)
{
    auto camera = SceneCamera {};
    camera.eye = eye;
    camera.view = Mat4::lookAt(eye, eye + direction, up);
    camera.verticalFov = std::numbers::pi_v<float> / 3.f;

    return camera;
}

SceneCamera cameraLookingDownFrom(float height)
{
    return cameraAt(upwards * height, downwards, north);
}

SceneCamera cameraOnTheStreet()
{
    return cameraAt(upwards * 2.f, north, upwards);
}

// White where the sun reaches, black in shadow.
struct SunlightShader final : ComposedProgram
{
    SunlightShader() { compile(); }

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override
    {
        EACP_GPU_FIELDS(visitor, viewProjection)
        shadow.visit(visitor);
    }

    void define() override
    {
        using namespace eacp::GPU;

        auto position = vertexInput(&MeshVertex::position);
        setPosition(viewProjection * float4(position, 1.f));

        auto world = varying(position);
        auto normal = float3(constant(0.f), 1.f, 0.f);
        auto filter = declareShadowFilter(*this, ShadowFilter::Taps9);
        auto lit = sampleShadow(*this, shadow, filter, world, normal);

        setFragment(float4(lit, lit, lit, 1.f));
    }

    eacp::GPU::Uniform<eacp::GPU::Float4x4> viewProjection;
    CascadedShadowReceiverUniforms shadow;
};

// A map of the sunlight on flat ground around the origin, north up.
struct SunlightMap final : eacp::GPU::GPUView
{
    SunlightMap(const SceneCamera& cameraToUse,
                float metresAcrossToShow,
                const ShadowCaster::Settings& settings = cityShadowSettings())
        : caster(settings)
        , camera(cameraToUse)
        , metresAcross(metresAcrossToShow)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) mapPixels, (float) mapPixels});
        ground.add(groundAround({}, metresAcross));

        auto pipeline = eacp::GPU::RenderPipelineDescriptor {};
        pipeline.sampleCount = 1;
        shader.prepare(pipeline);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        caster.draw(frame,
                    {.meshes = casters.shadowCasters(), .walls = {}},
                    camera,
                    aspectRatio,
                    towardsSun);

        shader.shadow.set(caster.shadowMap());
        shader.viewProjection = projectionOverGround();

        auto pass = frame.beginPass();
        pass.setPipeline(shader.pipeline());
        pass.setUniforms(shader);
        shader.bindTextures(pass);

        for (const auto& mesh: ground.shadowCasters())
        {
            pass.setVertexBuffer(*mesh.vertices);
            pass.drawIndexed(*mesh.indices, mesh.indexCount, mesh.indexFormat);
        }
    }

    Image imageNow()
    {
        auto image = renderToImage(1.f);
        check(image.isValid());
        return image;
    }

    Mat4 projectionOverGround() const
    {
        constexpr auto height = 1000.f;
        const auto half = metresAcross * 0.5f;

        return Mat4::orthographic(-half, half, -half, half, 1.f, 2.f * height)
               * Mat4::lookAt(upwards * height, {}, north);
    }

    Vec3 groundAt(int x, int y) const
    {
        const auto metresPerPixel = metresAcross / (float) mapPixels;
        auto offset = [&](int pixel)
        { return ((float) pixel + 0.5f) * metresPerPixel - metresAcross * 0.5f; };

        return {offset(x), 0.f, offset(y)};
    }

    ShadowCaster caster;
    MeshRenderer casters {1};
    MeshRenderer ground {1};
    SunlightShader shader;
    SceneCamera camera;
    float metresAcross;
};

bool isShadowed(const Color& pixel)
{
    return pixel.r < 0.5f;
}

bool isShadowedAtOrigin(const Image& image)
{
    return isShadowed(image.at(mapPixels / 2, mapPixels / 2));
}

// In metres from the origin.
struct ShadowExtent
{
    float awayFromSun = 0.f;
    float towardsSun = 0.f;
    float sideways = 0.f;
    int pixels = 0;
};

ShadowExtent shadowExtentOn(SunlightMap& map)
{
    const auto image = map.imageNow();
    const auto across = cross(upwards, awayFromSun);
    auto extent = ShadowExtent {};

    for (auto y = 0; y < mapPixels; ++y)
        for (auto x = 0; x < mapPixels; ++x)
        {
            if (!isShadowed(image.at(x, y)))
                continue;

            const auto ground = map.groundAt(x, y);
            const auto along = dot(ground, awayFromSun);
            const auto aside = std::abs(dot(ground, across));

            extent.awayFromSun = std::max(extent.awayFromSun, along);
            extent.towardsSun = std::max(extent.towardsSun, -along);
            extent.sideways = std::max(extent.sideways, aside);
            ++extent.pixels;
        }

    return extent;
}

std::function<void()> withDevice(void (*body)())
{
    return [body]
    {
        if (eacp::GPU::Device::shared().isValid())
            body();
        else
            std::puts("SKIPPED: no GPU");
    };
}

void addTileGrid(MeshRenderer& renderer, int tilesAcross)
{
    constexpr auto tileSize = 160.f;
    const auto middleTile = 0.5f * (float) (tilesAcross - 1);

    for (auto row = 0; row < tilesAcross; ++row)
        for (auto column = 0; column < tilesAcross; ++column)
        {
            const auto foot = Vec3 {((float) column - middleTile) * tileSize,
                                    0.f,
                                    ((float) row - middleTile) * tileSize};
            const auto height = 20.f + 40.f * (float) ((row * 7 + column * 3) % 5);

            renderer.add(towerAt(foot, tileSize * 0.5f, height));
        }
}
} // namespace

auto tShadowLength =
    test("ShadowCaster/aBoxShadowsThePlaneAwayFromTheSunFor787OfItsHeight") =
        withDevice(
            []
            {
                constexpr auto height = 100.f;
                constexpr auto halfWidth = 2.f;
                constexpr auto tolerance = 1.5f;
                const auto cornerReach =
                    halfWidth * (std::abs(awayFromSun.x) + std::abs(awayFromSun.z));

                auto map = SunlightMap {cameraLookingDownFrom(200.f), 200.f};
                map.casters.add(towerAt({}, halfWidth, height));

                const auto extent = shadowExtentOn(map);
                const auto length = extent.awayFromSun - cornerReach;

                std::printf("shadow of a %.0f m box: %.2f m\n", height, length);

                check(std::abs(length - shadowLengthPerHeight * height) < tolerance);
                check(extent.towardsSun < cornerReach + tolerance);
                check(extent.sideways < cornerReach + tolerance);
            });

auto tPlaneCasts = test("ShadowCaster/groundThatCastsDoesNotShadowItself") =
    withDevice(
        []
        {
            auto map = SunlightMap {cameraLookingDownFrom(200.f), 200.f};
            map.casters.add(groundAround({}, 2000.f));

            check(shadowExtentOn(map).pixels == 0);
            check(map.caster.lastDrawn(0).meshes == 1);
        });

auto tCulled = test("ShadowCaster/aTileIsDrawnOnlyIntoTheCascadesItCanShade") =
    withDevice(
        []
        {
            auto map = SunlightMap {cameraOnTheStreet(), 200.f};
            map.casters.add(towerAt(north * 1000.f, 80.f, 20.f));
            map.casters.add(towerAt(north * 8000.f, 80.f, 20.f));
            map.imageNow();

            check(map.caster.cascadeCount() == 4);
            check(map.caster.lastDrawn(0).meshes == 0);
            check(map.caster.lastDrawn(3).meshes == 1);
            check(map.caster.lastDrawn(3).triangles == 12);
        });

auto tTowerOutsideView = test("ShadowCaster/aTallTowerOutsideTheViewStillShadesIt") =
    withDevice(
        []
        {
            constexpr auto roof = 541.f;
            constexpr auto heightShadingTheOrigin = 500.f;

            const auto foot =
                awayFromSun * (-heightShadingTheOrigin * shadowLengthPerHeight);
            const auto tower = towerAt(foot, 30.f, roof);
            const auto camera = cameraLookingDownFrom(40.f);

            const auto view = Frustum::fromViewProjection(
                camera.viewProjection(aspectRatio), FrustumPlanes::SidesNearAndFar);
            check(!view.containsBox(tower.bounds));

            auto map = SunlightMap {camera, 20.f};
            map.casters.add(tower);

            check(isShadowedAtOrigin(map.imageNow()));
            check(map.caster.lastDrawn(0).meshes == 1);

            auto shortReach = cityShadowSettings();
            shortReach.casterReach = CascadedShadowMapSettings {}.casterReach;

            auto clipped = SunlightMap {camera, 20.f, shortReach};
            clipped.casters.add(tower);

            check(!isShadowedAtOrigin(clipped.imageNow()));
        });

auto tSteady = test("ShadowCaster/shadowEdgesStayStillAsTheCameraMoves") =
    withDevice(
        []
        {
            constexpr auto oneStep = 1.01f / 255.f;
            constexpr auto metresShown = 30.f;

            auto map = SunlightMap {cameraLookingDownFrom(200.f), metresShown};
            map.casters.add(towerAt({}, 5.f, 10.f));

            const auto still = map.imageNow();
            auto shadowed = 0;
            auto changed = 0;

            for (auto step: {Vec3 {1.f, 0.f, 0.f}, {0.37f, 0.f, -0.61f}})
            {
                map.camera = cameraAt(upwards * 200.f + step, downwards, north);
                const auto moved = map.imageNow();

                for (auto y = 0; y < mapPixels; ++y)
                    for (auto x = 0; x < mapPixels; ++x)
                    {
                        shadowed += isShadowed(still.at(x, y));
                        changed += !eacp::Testing::isNearColor(
                            still.at(x, y), moved.at(x, y), oneStep);
                    }
            }

            std::printf(
                "pixels changed by moving: %d, shadowed: %d\n", changed, shadowed);
            check(shadowed > 1000);
            check(changed < shadowed / 100);
        });

auto tFlight = test("ShadowCaster/cascadesGrowInStepsAsTheEyeClimbs") = []
{
    const auto street = cityShadowSettings();
    check(cityShadowSettings(90.f) == street);
    check(cityShadowSettings(250.f) == cityShadowSettings(270.f));

    auto reach = street.shadowDistance;
    auto firstSplit = 0.f;

    for (auto altitude: {150.f, 300.f, 600.f, 1200.f})
    {
        auto camera = cameraLookingDownFrom(altitude);
        camera.nearPlane = 1.f;
        camera.farPlane = std::numeric_limits<float>::infinity();

        const auto settings = cityShadowSettings(altitude);
        const auto cascades = fitShadowCascades(camera, 1.f, towardsSun, settings);

        check(cascades[0].farDistance > firstSplit);
        check(cascades[0].farDistance >= altitude);
        check(cascades[0].farDistance < altitude * 1.5f);
        check(settings.shadowDistance > reach);

        firstSplit = cascades[0].farDistance;
        reach = settings.shadowDistance;
    }
};

struct RecordingSource final : ShadowSource
{
    void prepareToCast(const eacp::GPU::RenderPipelineDescriptor& pipeline) override
    {
        ++timesPrepared;
        shader.prepare(pipeline);
    }

    void cast(ShadowCascadePass& cascade) override
    {
        ++timesCast;
        cascade.draw(shader, tower.shadowCasters());
    }

    MeshRenderer tower {1};
    ShadowCasterShader shader {CasterVertices::mesh};
    int timesPrepared = 0;
    int timesCast = 0;
};

auto tSource = test("ShadowCaster/anAddedSourceCastsIntoEveryCascade") = withDevice(
    []
    {
        auto source = RecordingSource {};
        source.tower.add(towerAt({}, 2.f, 10.f));

        auto map = SunlightMap {cameraLookingDownFrom(40.f), 20.f};
        check(!isShadowedAtOrigin(map.imageNow()));

        map.caster.addSource(source);
        check(isShadowedAtOrigin(map.imageNow()));
        check(map.caster.lastDrawn(0).meshes == 1);
        check(source.timesCast == 4);

        map.imageNow();
        check(source.timesPrepared == 1);

        auto otherBias = cityShadowSettings();
        otherBias.depthBiasSlope += 1.f;
        map.caster.setSettings(otherBias);
        map.imageNow();
        check(source.timesPrepared == 2);
    });

auto tGrid = test("ShadowCaster/drawsPerCascadeForAGridOfTiles") = withDevice(
    []
    {
        auto map = SunlightMap {cameraOnTheStreet(), 200.f};
        addTileGrid(map.casters, 40);
        map.imageNow();

        auto& caster = map.caster;
        const auto tiles = map.casters.meshCount();
        auto drawnIntoNearer = 0;

        for (auto cascade = 0; cascade < caster.cascadeCount(); ++cascade)
        {
            const auto& fit = caster.shadowMap().getCascade(cascade);
            const auto& drawn = caster.lastDrawn(cascade);

            std::printf("cascade %d, to %.0f m, %.3f m a texel: %d of %d tiles\n",
                        cascade,
                        fit.farDistance,
                        fit.texelWorldSize,
                        drawn.meshes,
                        tiles);

            check(drawn.meshes > 0);
            check(drawn.meshes >= drawnIntoNearer);
            check(drawn.triangles == 12 * drawn.meshes);
            drawnIntoNearer = drawn.meshes;
        }

        check(caster.lastDrawn(0).meshes < 20);
        check(caster.lastDrawn(3).meshes < tiles / 2);
    });

auto tMemory = test("ShadowCaster/withTheFilterOffNothingIsDrawnOrHeld") =
    withDevice(
        []
        {
            constexpr auto texels = std::int64_t {4} * 2048 * 2048;
            constexpr auto depthBytes = 4;

            auto map = SunlightMap {cameraLookingDownFrom(200.f), 200.f};
            map.casters.add(towerAt({}, 2.f, 100.f));
            map.imageNow();

            std::printf("shadow maps: %lld bytes\n",
                        (long long) map.caster.gpuBytes());
            check(map.caster.gpuBytes() > texels * depthBytes);

            auto off = cityShadowSettings();
            off.filter = ShadowFilter::Off;
            map.caster.setSettings(off);
            map.imageNow();

            check(map.caster.cascadeCount() == 0);
            check(map.caster.lastDrawn(0).meshes == 0);
            check(map.caster.gpuBytes() == 0);
        });
} // namespace ShadowCasterTests
