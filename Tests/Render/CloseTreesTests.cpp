#include "Offscreen.h"

#include <blendiny/Render/TreeRenderer.h>

#include <eacp/Core/Maths/Constants.h>

#include <cmath>

using namespace nano;

namespace CloseTreesTests
{
using namespace RenderTests;
using namespace blendiny::Render;
using eacp::Vector;

namespace
{
constexpr auto halfSize = 20.f;
constexpr auto allCovered = std::uint8_t {255};
constexpr auto notCovered = std::uint8_t {0};

// Bark for the close template, which takes the red of treeAt(), and leaves for the
// near one, which takes its green.
TreeTemplate boxOf(bool isLeaf, float halfWidth = halfSize)
{
    const auto box = boxAt({}, halfWidth, Color::white());
    auto result = TreeTemplate {};

    for (const auto& vertex: box.vertices)
        result.addVertex(vertex.position,
                         unpackedNormal(vertex.normal),
                         1.f,
                         isLeaf,
                         {0.5f, isLeaf ? 0.5f : 0.f});

    result.indices = box.indices;
    return result;
}

LeafImage evenImage(std::uint8_t coverage)
{
    constexpr auto plainTone = std::uint8_t {128};
    auto image = LeafImage {.size = 2, .numLevels = 2, .bytes = {}};

    for (auto texel = 0; texel < 5; ++texel)
    {
        image.bytes.add(coverage);
        image.bytes.add(plainTone);
    }

    return image;
}

TreeForm formWith(TreeTemplate closeTemplate, std::uint8_t coverage = allCovered)
{
    return {.nearTemplate = boxOf(true),
            .farTemplate = boxOf(true),
            .closeTemplate = std::move(closeTemplate),
            .leafImage = evenImage(coverage)};
}

TreeInstance treeAt(const Vec3& position, float turns = 0.f)
{
    auto tree =
        TreeInstance {.position = position, .yaw = turns * eacp::Maths::twoPi};
    tree.leafAndForm = eacp::GPU::SNorm16x4::from(0.f, 0.35f, 0.f, 0.f);
    tree.bark = eacp::GPU::UNorm8x4::fromFloats(0.35f, 0.f, 0.f, 0.f);
    return tree;
}

struct CloseTreeView final : eacp::GPU::GPUView
{
    CloseTreeView(int samples, const TreeForm& form)
        : trees(samples, std::span {&form, 1})
        , meshes(samples)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});
        caster.addSource(trees);

        const auto light = withoutAir(mattDaylight());
        meshes.setLight(light);
        trees.setLight(light);
    }

    void plant(const TreeInstance& tree)
    {
        const auto tile = std::as_bytes(std::span {&tree, 1});
        trees.setTiles(std::span {&tile, 1});
    }

    void render(eacp::GPU::Frame& frame) override
    {
        constexpr auto aspectRatio = 1.f;

        if (castsShadows)
        {
            trees.setShadowEye(camera.eye);
            caster.draw(frame,
                        {.meshes = meshes.shadowCasters(), .walls = {}},
                        camera,
                        aspectRatio,
                        lightAt({}, 0.f).towardsSun);
            meshes.setShadow(caster);
        }

        const auto viewProjection =
            Mat4::perspectiveReversedZ(aspectRatio, camera.verticalFov, 0.09f)
            * camera.view;

        {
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

    TreeRenderer trees;
    MeshRenderer meshes;
    ShadowCaster caster;
    SceneTarget scene;
    EACPModels::SceneCamera camera;
    bool castsShadows = false;
};

std::function<void()> withEachSampleCount(void (*body)(int samples))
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
} // namespace

auto tCloseSwap = test("CloseTrees/closeTreesTurnNearOneByOneAndNeverVanish") =
    withEachSampleCount(
        [](int samples)
        {
            constexpr auto halfWidthInPixels = 8;
            constexpr auto wideEnoughToFillThem = 40.f;
            auto form = formWith(boxOf(false, wideEnoughToFillThem));
            form.nearTemplate = boxOf(true, wideEnoughToFillThem);
            form.farTemplate = form.nearTemplate;
            auto view = CloseTreeView {samples, form};

            for (auto turns: {0.1f, 0.5f, 0.9f})
            {
                const auto tree = treeAt({}, turns);
                const auto start = closeTreeChangeStart(tree);
                view.plant(tree);

                check(start >= nearestCloseTreeChange);
                check(start + closeTreeChangeLength <= farthestCloseTreeChange);

                for (auto distance = nearestCloseTreeChange - 3.f;
                     distance < farthestCloseTreeChange + 3.f;
                     distance += 2.f)
                {
                    const auto image = view.imageOf({}, south * distance);
                    auto numClose = 0;
                    auto numNear = 0;
                    auto numPixels = 0;

                    for (auto y = -halfWidthInPixels; y < halfWidthInPixels; ++y)
                        for (auto x = -halfWidthInPixels; x < halfWidthInPixels; ++x)
                        {
                            const auto pixel = image.at(middle + x, middle + y);
                            numClose += pixel.r > 2.f * pixel.g ? 1 : 0;
                            numNear += pixel.g > 2.f * pixel.r ? 1 : 0;
                            ++numPixels;
                        }

                    const auto changed = std::clamp(
                        (distance - start) / closeTreeChangeLength, 0.f, 1.f);
                    const auto shareNear = (float) numNear / (float) numPixels;

                    check(numClose + numNear == numPixels);
                    check(std::abs(shareNear - changed) < 0.07f);
                    check(changed > 0.f || numNear == 0);
                    check(changed < 1.f || numClose == 0);
                }
            }
        });

auto tCloseCounts = test("CloseTrees/onlyTreesInReachAndInViewAreDrawnClose") =
    withEachSampleCount(
        [](int samples)
        {
            auto form = formWith(boxOf(false, 1.f));
            form.nearTemplate = boxOf(true, 1.f);
            form.farTemplate = boxOf(true, 1.f);

            auto view = CloseTreeView {samples, form};
            const auto justOutOfReach = farthestCloseTreeChange + 5.f;
            const auto trees = Vector<TreeInstance> {treeAt(north * 10.f),
                                                     treeAt(north * 150.f),
                                                     treeAt(north * justOutOfReach),
                                                     treeAt(south * 10.f)};
            const auto tile = std::as_bytes(std::span {trees.data(), 4u});
            view.trees.setTiles(std::span {&tile, 1});
            view.imageOf(north * 10.f, {});

            check(view.trees.lastDrawn().closeTrees == 2);
            check(view.trees.lastDrawn().nearTrees == 4);
        });

auto tCutOut = test("CloseTrees/whatTheLeafImageLeavesOutIsSeenThrough") =
    withEachSampleCount(
        [](int samples)
        {
            const auto shown = [&](std::uint8_t coverage)
            {
                auto view =
                    CloseTreeView {samples, formWith(boxOf(true, 2.f), coverage)};
                view.plant(treeAt({}));
                return view.imageOf({}, south * 10.f).at(middle, middle);
            };

            check(isGreen(shown(allCovered)));
            check(isUntouched(shown(notCovered)));
        });

auto tBothSides = test("CloseTrees/leafCardsShowFromBothSides") =
    withEachSampleCount(
        [](int samples)
        {
            auto card = TreeTemplate {};

            for (auto corner: {Vec3 {-3.f, -3.f, 0.f},
                               Vec3 {3.f, -3.f, 0.f},
                               Vec3 {3.f, 3.f, 0.f},
                               Vec3 {-3.f, 3.f, 0.f}})
                card.addVertex(corner, upwards, 1.f, true, {0.5f, 0.5f});

            card.indices = {0, 1, 2, 0, 2, 3};
            auto view = CloseTreeView {samples, formWith(card)};
            view.plant(treeAt({}));

            check(isGreen(view.imageOf({}, south * 10.f).at(middle, middle)));
            check(isGreen(view.imageOf({}, north * 10.f).at(middle, middle)));
        });

auto tCloseShadows = test("CloseTrees/closeTreesCastTheHolesOfTheirLeaves") =
    withEachSampleCount(
        [](int samples)
        {
            constexpr auto height = 20.f;
            constexpr auto shadowLengthPerHeight = 0.787f;
            const auto sun = lightAt({}, 0.f).towardsSun;
            const auto away = normalize(Vec3 {-sun.x, 0.f, -sun.z});
            const auto shaded = away * (height * shadowLengthPerHeight);

            const auto groundWith = [&](std::uint8_t coverage, float distance)
            {
                auto form = formWith(boxOf(true, 2.f), coverage);
                form.nearTemplate = boxOf(true, 2.f);
                form.farTemplate = boxOf(true, 2.f);

                auto view = CloseTreeView {samples, form};
                view.castsShadows = true;
                view.meshes.add(boxAt(downwards * 500.f, 500.f, Color::white()));
                view.plant(treeAt(upwards * height));

                const auto eye = shaded + (away + upwards) * (0.7f * distance);
                return view.imageOf(shaded, eye).at(middle, middle).g;
            };

            for (auto distance: {8.f, 90.f})
                check(groundWith(notCovered, distance)
                      > groundWith(allCovered, distance) + 0.2f);

            // From here the solid crown casts, whatever its leaves cover.
            const auto afar = farthestCloseTreeChange + 30.f;
            check(
                std::abs(groundWith(notCovered, afar) - groundWith(allCovered, afar))
                < 0.02f);
        });

auto tShadowSwap = test("CloseTrees/shadowsChangeHalfwayThroughTheSwap") = []
{
    const auto tree = treeAt({}, 0.4f);
    const auto halfway = closeTreeChangeStart(tree) + 0.5f * closeTreeChangeLength;

    check(castsCloseShadow(tree, south * (halfway - 0.1f)));
    check(!castsCloseShadow(tree, south * (halfway + 0.1f)));
};
} // namespace CloseTreesTests
