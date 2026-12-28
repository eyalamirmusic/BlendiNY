#include "Offscreen.h"

#include <blendiny/Render/TreeRenderer.h>

using namespace nano;

namespace TreeShadowTests
{
using namespace RenderTests;
using namespace blendiny::Render;
using eacp::Vector;

namespace
{
constexpr auto shadowLengthPerHeight = 0.787f;
constexpr auto trianglesOfNearBox = 12;
constexpr auto trianglesOfFarBox = 10;

const auto towardsSun = lightAt({}, 0.f).towardsSun;
const auto awayFromSun = normalize(Vec3 {-towardsSun.x, 0.f, -towardsSun.z});

Vec3 whereShadowFalls(const Vec3& foot, float height)
{
    return foot + awayFromSun * (height * shadowLengthPerHeight);
}

TreeTemplate boxTemplate(const Vec3& centre, float halfSize, bool isLeaf)
{
    const auto box = boxAt(centre, halfSize, Color::white());
    auto result = TreeTemplate {};

    for (const auto& vertex: box.vertices)
        result.addVertex(
            vertex.position, unpackedNormal(vertex.normal), 1.f, isLeaf);

    result.indices = box.indices;
    return result;
}

TreeForm boxTree(const Vec3& centre, float nearHalfSize, float farHalfSize)
{
    return {boxTemplate(centre, nearHalfSize, true),
            boxTemplate(centre, farHalfSize, true)};
}

TreeForm boxTree(const Vec3& centre)
{
    return boxTree(centre, 1.f, 1.f);
}

TreeInstance greyTreeAt(const Vec3& foot, float scale = 1.f)
{
    auto tree = TreeInstance {.position = foot, .scale = {scale, scale, scale}};
    tree.leafAndForm = eacp::GPU::SNorm16x4::from(0.4f, 0.4f, 0.4f, 0.f);
    tree.bark = eacp::GPU::UNorm8x4::fromFloats(0.4f, 0.4f, 0.4f, 0.f);
    return tree;
}

struct TreeShadowView final : eacp::GPU::GPUView
{
    TreeShadowView(int samples, const TreeForm& form)
        : trees(samples, std::span {&form, 1})
        , meshes(samples)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});
        caster.addSource(trees);
        useSun(lightAt({}, 0.f).sunIntensity);
    }

    void useSun(float intensity)
    {
        auto light = mattDaylight();
        light.fogDensity = 0.f;
        light.sunIntensity = intensity;
        meshes.setLight(light);
        trees.setLight(light);
    }

    void plant(const TreeInstance& tree)
    {
        const auto tile = std::as_bytes(std::span {&tree, 1});
        trees.setTiles(std::span {&tile, 1});
    }

    void addGround()
    {
        constexpr auto halfSize = 500.f;
        meshes.add(boxAt(downwards * halfSize, halfSize, Color::fromRGB(0xbcbcbc)));
    }

    void useShadows(bool shouldUse)
    {
        auto settings = cityShadowSettings();

        if (!shouldUse)
            settings.filter = EACPModels::Blocks::ShadowFilter::Off;

        caster.setSettings(settings);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        constexpr auto aspectRatio = 1.f;
        caster.draw(frame,
                    {.meshes = meshes.shadowCasters(), .walls = {}},
                    camera,
                    aspectRatio,
                    towardsSun);
        meshes.setShadow(caster);
        trees.setShadow(caster);

        {
            const auto viewProjection =
                Mat4::perspectiveReversedZ(aspectRatio, camera.verticalFov, 0.09f)
                * camera.view;
            auto pass = scene.beginPass(frame, {});
            meshes.draw(pass, viewProjection);
            trees.draw(pass, viewProjection, camera.eye);
        }

        scene.present(frame);
    }

    Image imageOf(const Vec3& target, const Vec3& eye)
    {
        const auto direction = normalize(target - eye);
        const auto up = std::abs(direction.y) > 0.9f ? north : upwards;

        camera.eye = eye;
        camera.view = Mat4::lookAt(eye, target, up);
        camera.verticalFov = std::numbers::pi_v<float> / 3.f;

        auto image = renderToImage(1.f);
        check(image.isValid());
        return image;
    }

    Color pixelAt(const Vec3& target, const Vec3& eye)
    {
        return imageOf(target, eye).at(middle, middle);
    }

    TreeRenderer trees;
    MeshRenderer meshes;
    ShadowCaster caster;
    SceneTarget scene;
    EACPModels::SceneCamera camera;
};

std::function<void()> withShadowSamples(void (*body)(int samples))
{
    return [body]
    {
        if (!eacp::GPU::Device::shared().isValid())
        {
            std::puts("SKIPPED: no GPU");
            return;
        }

        for (auto samples: {1, 4})
            body(samples);
    };
}

bool isSameLight(const Color& a, const Color& b)
{
    constexpr auto twoSteps = 2.01f / 255.f;
    return eacp::Testing::isNearColor(a, b, twoSteps);
}

bool showTheSame(const Image& a, const Image& b)
{
    for (auto y = 0; y < imageSize; ++y)
        for (auto x = 0; x < imageSize; ++x)
            if (!isSameLight(a.at(x, y), b.at(x, y)))
                return false;

    return true;
}
} // namespace

auto tTreeShadowDetail = test("TreeShadows/coarserMapsTakeFarTreesThenNone") = []
{
    check(treeShadowDetail(0.05f) == TreeDetail::Near);
    check(treeShadowDetail(largestNearTreeShadowTexel) == TreeDetail::Near);
    check(treeShadowDetail(largestNearTreeShadowTexel * 1.01f) == TreeDetail::Far);
    check(treeShadowDetail(largestTreeShadowTexel) == TreeDetail::Far);
    check(!treeShadowDetail(largestTreeShadowTexel * 1.01f).has_value());
};

auto tTreeCascades =
    test("TreeShadows/eachCascadeDrawsTheTemplateItsTexelsCanShow") =
        withShadowSamples(
            [](int samples)
            {
                auto form = boxTree(upwards);
                form.farTemplate.indices.resize(trianglesOfFarBox * 3);

                auto view = TreeShadowView {samples, form};
                view.plant(greyTreeAt(north * 5.f));

                auto numNear = 0;
                auto numFar = 0;
                auto numWithout = 0;

                for (auto altitude: {0.f, 1000.f})
                {
                    view.caster.setSettings(cityShadowSettings(altitude));
                    view.imageOf(north * 5.f, upwards);

                    for (auto index = 0; index < view.caster.cascadeCount(); ++index)
                    {
                        const auto texel =
                            view.caster.shadowMap().getCascade(index).texelWorldSize;
                        const auto detail = treeShadowDetail(texel);
                        const auto triangles =
                            view.caster.lastDrawn(index).triangles;

                        if (detail == TreeDetail::Near)
                            check(triangles == trianglesOfNearBox);
                        else if (detail == TreeDetail::Far)
                            check(triangles == trianglesOfFarBox);
                        else
                            check(triangles == 0);

                        numNear += detail == TreeDetail::Near;
                        numFar += detail == TreeDetail::Far;
                        numWithout += !detail.has_value();
                    }
                }

                check(numNear > 0);
                check(numFar > 0);
                check(numWithout > 0);
            });

auto tTreeCasts = test("TreeShadows/treesShadeTheGroundNearAndFar") =
    withShadowSamples(
        [](int samples)
        {
            constexpr auto scale = 6.f;
            constexpr auto crownHeight = 4.f;
            auto view = TreeShadowView {samples, boxTree(upwards * crownHeight)};
            view.addGround();

            const auto shaded = whereShadowFalls({}, crownHeight * scale);
            const auto open = shaded * -1.f;

            for (auto distance: {10.f, 160.f, 200.f, 300.f})
            {
                const auto above = upwards * distance;
                view.trees.setTiles({});
                const auto sunlit = view.pixelAt(shaded, shaded + above);

                view.plant(greyTreeAt({}, scale));
                check(isSameLight(view.pixelAt(open, open + above), sunlit));
                check(view.pixelAt(shaded, shaded + above).g < sunlit.g - 0.2f);
            }
        });

auto tTreeReceives = test("TreeShadows/aShadedTreeKeepsTheLightOfTheSkyOnly") =
    withShadowSamples(
        [](int samples)
        {
            constexpr auto scale = 6.f;

            for (auto isLeaf: {true, false})
            {
                const auto shape = boxTemplate(upwards, 1.f, isLeaf);
                auto view = TreeShadowView {samples, {shape, shape}};
                view.plant(greyTreeAt({}, scale));

                for (auto distance: {8.f, 250.f})
                {
                    const auto top = upwards * (2.f * scale);
                    const auto eye = top + upwards * distance;
                    const auto sunlit = view.pixelAt(top, eye);

                    view.useSun(0.f);
                    const auto sunless = view.pixelAt(top, eye);
                    view.useSun(lightAt({}, 0.f).sunIntensity);
                    check(sunless.g < sunlit.g - 0.1f);

                    auto shadedView = TreeShadowView {samples, {shape, shape}};
                    shadedView.plant(greyTreeAt({}, scale));
                    shadedView.meshes.add(
                        boxAt(top + towardsSun * 60.f, 15.f, Color::white()));
                    check(isSameLight(shadedView.pixelAt(top, eye), sunless));
                }
            }
        });

auto tTreeAcne = test("TreeShadows/aLoneCrownIsNotShadedByEitherOfItsTemplates") =
    withShadowSamples(
        [](int samples)
        {
            constexpr auto scale = 5.f;
            const auto centre = upwards * (2.f * scale);

            auto view = TreeShadowView {samples, boxTree(upwards * 2.f, 1.f, 1.15f)};
            view.plant(greyTreeAt({}, scale));

            for (auto distance: {12.f, 40.f, 90.f, 150.f, 200.f, 300.f})
                for (auto side: {upwards, south, normalize(south + west + upwards)})
                {
                    const auto eye = centre + side * distance;
                    view.useShadows(false);
                    const auto unshadowed = view.imageOf(centre, eye);
                    check(!isUntouched(unshadowed.at(middle, middle)));

                    view.useShadows(true);
                    check(showTheSame(view.imageOf(centre, eye), unshadowed));
                }
        });

auto tCrownOnCrown = test("TreeShadows/theSunnyPartOfACrownShadesThePartBehindIt") =
    withShadowSamples(
        [](int samples)
        {
            const auto lowerTop = upwards * 2.f;
            const auto upperCentre = lowerTop + towardsSun * 6.f;
            auto shape = boxTemplate(upwards, 1.f, true);
            const auto upper = boxTemplate(upperCentre, 1.f, true);
            const auto first = (std::uint32_t) shape.vertices.size();

            for (const auto& vertex: upper.vertices)
                shape.vertices.add(vertex);

            for (auto index: upper.indices)
                shape.indices.add(first + index);

            auto view = TreeShadowView {samples, {shape, shape}};
            view.plant(greyTreeAt({}));

            const auto eye = lowerTop + upwards * 3.f + awayFromSun * 2.f;
            view.useShadows(false);
            const auto unshadowed = view.pixelAt(lowerTop, eye);
            view.useShadows(true);
            check(view.pixelAt(lowerTop, eye).g < unshadowed.g - 0.1f);
        });
} // namespace TreeShadowTests
