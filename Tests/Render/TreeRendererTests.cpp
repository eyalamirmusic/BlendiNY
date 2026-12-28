#include "Offscreen.h"

#include <blendiny/Render/TreeRenderer.h>

#include <eacp/Core/Maths/Constants.h>

#include <cmath>

using namespace nano;

namespace TreeRendererTests
{
using namespace RenderTests;
using namespace blendiny::Render;
using eacp::Vector;

namespace
{
using Trees = Vector<TreeInstance>;

constexpr auto quarterTurn = eacp::Maths::twoPi / 4.f;

TreeTemplate templateOf(const Mesh& mesh, bool isLeaf, float shade = 1.f)
{
    auto result = TreeTemplate {};

    for (const auto& vertex: mesh.vertices)
        result.addVertex(
            vertex.position, unpackedNormal(vertex.normal), shade, isLeaf);

    result.indices = mesh.indices;
    return result;
}

// Green up close and red from afar, with the instances of treeAt().
TreeForm boxForm(const Vec3& centre = {}, float halfSize = 1.f)
{
    const auto box = boxAt(centre, halfSize, Color::white());
    return {templateOf(box, true), templateOf(box, false)};
}

struct FlatPart
{
    bool isLeaf;
    Vec3 normal;
};

// flatLandToTheNorth() as part of a tree. Its cards are leaves without gaps.
TreeForm flatForm(TreeLeaves leaves,
                  const FlatPart& part,
                  float nearShade,
                  float farShade)
{
    constexpr auto allCovered = std::uint8_t {255};
    constexpr auto plainTone = std::uint8_t {128};

    const auto land =
        flatLandToTheNorth({nearShade, 0.f, 0.f}, {farShade, 0.f, 0.f});
    auto flat = TreeTemplate {};

    for (const auto& vertex: land.vertices)
        flat.addVertex(vertex.position,
                       part.normal,
                       (float) vertex.colour.values[0] / 255.f,
                       part.isLeaf);

    flat.indices = land.indices;

    if (leaves == TreeLeaves::Solid)
        return {.nearTemplate = flat, .farTemplate = flat};

    return {
        .nearTemplate = flat,
        .farTemplate = flat,
        .closeTemplate = flat,
        .leafImage = {.size = 1, .numLevels = 1, .bytes = {allCovered, plainTone}}};
}

TreeInstance treeAt(const Vec3& position, int form = 0)
{
    constexpr auto greenThatKeepsItsHueInTheSun = 0.35f;

    auto tree = TreeInstance {.position = position};
    tree.leafAndForm =
        eacp::GPU::SNorm16x4::from(0.f, greenThatKeepsItsHueInTheSun, 0.f, 0.f);
    tree.leafAndForm.values[3] = (std::int16_t) form;
    tree.bark = eacp::GPU::UNorm8x4::fromFloats(1.f, 0.f, 0.f, 0.f);
    return tree;
}

struct TreeView final : eacp::GPU::GPUView
{
    TreeView(int samples, const Vector<TreeForm>& forms)
        : trees(samples, forms)
        , meshes(samples)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});
        meshes.setLight(mattDaylight());
    }

    void setTiles(const Vector<Trees>& tiles)
    {
        auto bytes = Vector<std::span<const std::byte>> {};

        for (const auto& tile: tiles)
            bytes.add(std::as_bytes(std::span {tile.data(), tile.getSize()}));

        trees.setTiles(bytes);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        {
            auto pass = scene.beginPass(frame, {});
            meshes.draw(pass, viewProjection);
            trees.draw(pass, viewProjection, eye);
        }

        scene.present(frame);
    }

    Image imageLooking(const Vec3& direction,
                       const Vec3& eyeToUse = {},
                       const Vec3& up = upwards)
    {
        constexpr auto fieldOfView = std::numbers::pi_v<float> / 3.f;
        constexpr auto nearDistance = 0.09f;

        eye = eyeToUse;
        viewProjection = Mat4::perspectiveReversedZ(1.f, fieldOfView, nearDistance)
                         * Mat4::lookAt(eye, eye + direction, up);

        auto image = renderToImage(1.f);
        check(image.isValid());
        return image;
    }

    TreeRenderer trees;
    MeshRenderer meshes;
    SceneTarget scene;
    Mat4 viewProjection;
    Vec3 eye;
};

std::function<void()> withSamples(void (*body)(int samples))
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

constexpr auto heightAbove = 10.f;

// With north at the top and plus x to the right.
Image mapOf(TreeView& view)
{
    return view.imageLooking(downwards, {0.f, heightAbove, 0.f}, north);
}

Color onMap(const Image& map, float x, float z)
{
    const auto pixelsPerMetre = (float) middle * std::sqrt(3.f) / heightAbove;

    return map.at(middle + (int) std::floor(x * pixelsPerMetre),
                  middle + (int) std::floor(z * pixelsPerMetre));
}

// A square that leans, so that uneven scaling changes the way it faces.
Mesh slopeWith(const TreeInstance& tree, const Color& colour)
{
    const auto placed = [&](const Vec3& point)
    {
        const auto scaled = tree.scale * point;
        const auto cosine = std::cos(tree.yaw);
        const auto sine = std::sin(tree.yaw);

        return tree.position
               + Vec3 {cosine * scaled.x + sine * scaled.z,
                       scaled.y,
                       cosine * scaled.z - sine * scaled.x};
    };

    const Vec3 corners[] = {placed({-9.f, -9.f, 9.f}),
                            placed({9.f, -9.f, 9.f}),
                            placed({9.f, 9.f, -9.f}),
                            placed({-9.f, 9.f, -9.f})};

    const auto normal =
        normalize(cross(corners[1] - corners[0], corners[3] - corners[0]));

    auto mesh = Mesh {};

    for (const auto& corner: corners)
        mesh.addVertex(corner, normal, colour);

    mesh.addTriangle(0, 1, 2);
    mesh.addTriangle(0, 2, 3);
    return mesh;
}

bool looksAlike(const Color& a, const Color& b)
{
    constexpr auto oneStep = 1.01f / 255.f;
    return eacp::Testing::isNearColor(a, b, oneStep);
}

auto tTreePlace = test("TreeRenderer/aTreeStandsWhereItsInstanceSays") = withSamples(
    [](int samples)
    {
        auto view = TreeView {samples, {boxForm()}};
        view.setTiles({{treeAt({3.f, 0.f, -2.f})}});
        const auto map = mapOf(view);

        check(isGreen(onMap(map, 3.f, -2.f)));
        check(isUntouched(onMap(map, -3.f, -2.f)));
        check(isUntouched(onMap(map, 3.f, 2.f)));
        check(isUntouched(onMap(map, 0.f, 0.f)));
        check(view.trees.treeCount() == 1);
    });

auto tTreeScale = test("TreeRenderer/scaleStretchesEachAxis") = withSamples(
    [](int samples)
    {
        auto view = TreeView {samples, {boxForm()}};
        auto tree = treeAt({});
        tree.scale = {3.f, 0.5f, 1.f};
        view.setTiles({{tree}});
        const auto map = mapOf(view);

        check(isGreen(onMap(map, 2.7f, 0.f)));
        check(isGreen(onMap(map, -2.7f, 0.7f)));
        check(isUntouched(onMap(map, 3.8f, 0.f)));
        check(isUntouched(onMap(map, 0.f, 1.6f)));

        const auto fromTheSouth = view.imageLooking(north, {0.f, 0.f, heightAbove});
        check(isGreen(onMap(fromTheSouth, 0.f, 0.3f)));
        check(isUntouched(onMap(fromTheSouth, 0.f, 1.f)));
        check(isUntouched(onMap(fromTheSouth, 0.f, -1.f)));
    });

auto tTreeYaw = test("TreeRenderer/yawTurnsPlusXNorthAfterScaling") = withSamples(
    [](int samples)
    {
        auto view = TreeView {samples, {boxForm({1.5f, 0.f, 0.f}, 0.5f)}};
        auto tree = treeAt({});
        tree.scale = {2.f, 1.f, 1.f};
        tree.yaw = quarterTurn;
        view.setTiles({{tree}});
        const auto map = mapOf(view);

        check(isGreen(onMap(map, 0.f, -2.3f)));
        check(isGreen(onMap(map, 0.f, -3.7f)));
        check(isUntouched(onMap(map, 0.9f, -3.f)));
        check(isUntouched(onMap(map, 0.f, 3.f)));
        check(isUntouched(onMap(map, 3.f, 0.f)));
        check(isUntouched(onMap(map, -3.f, 0.f)));
    });

auto tTreeLight = test("TreeRenderer/anUnevenlyScaledTreeIsLitLikeTheSameMesh") =
    withSamples(
        [](int samples)
        {
            constexpr auto linearOfHalfReflecting = 0.5029f;
            const auto halfReflecting = Color::fromRGB(0xbcbcbc);

            const auto unplaced = slopeWith(TreeInstance {}, halfReflecting);

            for (auto yaw: {0.f, 0.6f, 2.5f, 4.f})
            {
                auto tree = treeAt({0.f, -5.f, 0.f});
                tree.scale = {1.f, 0.3f, 1.4f};
                tree.yaw = yaw;
                tree.leafAndForm = eacp::GPU::SNorm16x4::from(1.f, 1.f, 1.f, 0.f);

                const auto baked = slopeWith(tree, halfReflecting);

                auto treeView = TreeView {
                    samples,
                    {{templateOf(unplaced, true, linearOfHalfReflecting), {}}}};
                treeView.setTiles({{tree}});

                auto meshView = TreeView {samples, {}};
                meshView.meshes.add(baked);

                const auto shown = mapOf(treeView).at(middle, middle);
                check(!isUntouched(shown));
                check(looksAlike(shown, mapOf(meshView).at(middle, middle)));
            }
        });

auto tTreeEdgeOn =
    test("TreeRenderer/treesSeenEdgeOnKeepToTheShadesOfTheirCorners") = withSamples(
        [](int samples)
        {
            constexpr auto pale = 1.f;
            constexpr auto dark = 0.f;
            constexpr auto grey = 0.3f;

            auto tree = treeAt({});
            tree.leafAndForm = eacp::GPU::SNorm16x4::from(1.f, 1.f, 1.f, 0.f);
            tree.bark = eacp::GPU::UNorm8x4::fromFloats(grey, grey, grey, 0.f);

            auto light = withoutAir(mattDaylight());
            light.groundColour = {};

            const auto bark = FlatPart {.isLeaf = false, .normal = upwards};
            const auto litLeaf = FlatPart {.isLeaf = true, .normal = upwards};
            const auto leafLitFromBehind =
                FlatPart {.isLeaf = true, .normal = downwards};

            for (auto leaves: {TreeLeaves::Solid, TreeLeaves::Cards})
                for (const auto& part: {bark, litLeaf, leafLitFromBehind})
                {
                    auto palest =
                        TreeView {samples, {flatForm(leaves, part, pale, pale)}};
                    auto darkNear =
                        TreeView {samples, {flatForm(leaves, part, dark, pale)}};
                    auto darkFar =
                        TreeView {samples, {flatForm(leaves, part, pale, dark)}};

                    for (auto* each: {&palest, &darkNear, &darkFar})
                    {
                        each->trees.setLight(light);
                        each->setTiles({{tree}});
                    }

                    checkNoneOutshines(palest, {&darkNear, &darkFar});

                    const auto numClose = leaves == TreeLeaves::Cards ? 1 : 0;
                    check(palest.trees.lastDrawn().closeTrees == numClose);
                }
        });

auto tTreeUnscaledNormals =
    test("TreeRenderer/theLightTestWouldNoticeUnscaledNormals") = withSamples(
        [](int samples)
        {
            const auto halfReflecting = Color::fromRGB(0xbcbcbc);

            auto tree = treeAt({0.f, -5.f, 0.f});
            tree.yaw = 2.5f;
            const auto even = slopeWith(tree, halfReflecting);
            tree.scale = {1.f, 0.3f, 1.4f};
            const auto uneven = slopeWith(tree, halfReflecting);

            auto evenView = TreeView {samples, {}};
            evenView.meshes.add(even);
            auto unevenView = TreeView {samples, {}};
            unevenView.meshes.add(uneven);

            check(!looksAlike(mapOf(evenView).at(middle, middle),
                              mapOf(unevenView).at(middle, middle)));
        });

auto tTreeSun = test("TreeRenderer/setLightReachesTheTrees") = withSamples(
    [](int samples)
    {
        auto view = TreeView {samples, {boxForm()}};
        view.setTiles({{treeAt({})}});
        const auto sunny = mapOf(view).at(middle, middle);

        auto light = lightAt({}, 0.f);
        light.sunIntensity = 0.f;
        view.trees.setLight(light);

        check(mapOf(view).at(middle, middle).g < sunny.g - 0.1f);
    });

auto tTreeTemplates = test("TreeRenderer/nearAndFarTemplatesSwapWithDistance") =
    withSamples(
        [](int samples)
        {
            constexpr auto halfSize = 20.f;
            auto view = TreeView {samples, {boxForm({}, halfSize)}};
            view.setTiles({{treeAt({})}});

            auto from = [&](float distance)
            {
                return view.imageLooking(north, {0.f, 0.f, distance})
                    .at(middle, middle);
            };

            check(isGreen(from(100.f)));
            check(view.trees.lastDrawn().nearTrees == 1);
            check(view.trees.lastDrawn().farTrees == 0);

            check(isRed(from(300.f)));
            check(view.trees.lastDrawn().nearTrees == 0);
            check(view.trees.lastDrawn().farTrees == 1);
        });

auto tTreeChange = test("TreeRenderer/treesChangeOneByOneAndNeverVanish") =
    withSamples(
        [](int samples)
        {
            constexpr auto halfSize = 50.f;
            constexpr auto halfWidthInPixels = 10;
            auto view = TreeView {samples, {boxForm({}, halfSize)}};

            for (auto turn: {0.1f, 0.5f, 0.9f})
            {
                auto tree = treeAt({});
                tree.yaw = turn * eacp::Maths::twoPi;
                view.setTiles({{tree}});

                const auto start = std::lerp(
                    nearestTreeChange, farthestTreeChange - treeChangeLength, turn);

                for (auto distance = nearestTreeChange - 10.f;
                     distance < farthestTreeChange + 10.f;
                     distance += 3.f)
                {
                    const auto image =
                        view.imageLooking(north, {0.f, 0.f, distance});
                    auto numNear = 0;
                    auto numFar = 0;
                    auto numPixels = 0;

                    for (auto y = -halfWidthInPixels; y < halfWidthInPixels; ++y)
                        for (auto x = -halfWidthInPixels; x < halfWidthInPixels; ++x)
                        {
                            const auto pixel = image.at(middle + x, middle + y);
                            numNear += pixel.g > 2.f * pixel.r ? 1 : 0;
                            numFar += pixel.r > 2.f * pixel.g ? 1 : 0;
                            ++numPixels;
                        }

                    const auto changed =
                        std::clamp((distance - start) / treeChangeLength, 0.f, 1.f);
                    const auto shareFar = (float) numFar / (float) numPixels;

                    check(numNear + numFar == numPixels);
                    check(std::abs(shareFar - changed) < 0.05f);
                    check(changed > 0.f || numFar == 0);
                    check(changed < 1.f || numNear == 0);
                }
            }
        });

auto tTreeForms = test("TreeRenderer/eachTreeTakesItsOwnForm") = withSamples(
    [](int samples)
    {
        auto view = TreeView {samples,
                              {boxForm({-3.f, 0.f, 0.f}), boxForm({3.f, 0.f, 0.f})}};

        view.setTiles({{treeAt({0.f, 0.f, 3.f}, 1), treeAt({0.f, 0.f, -3.f}, 0)},
                       {treeAt({}, 1)}});
        const auto map = mapOf(view);

        check(isGreen(onMap(map, 3.f, 3.f)));
        check(isUntouched(onMap(map, -3.f, 3.f)));
        check(isGreen(onMap(map, -3.f, -3.f)));
        check(isUntouched(onMap(map, 3.f, -3.f)));
        check(isGreen(onMap(map, 3.f, 0.f)));
        check(isUntouched(onMap(map, -3.f, 0.f)));
    });

auto tTreeCulling = test("TreeRenderer/tilesOutOfViewAreCulledWhole") = withSamples(
    [](int samples)
    {
        constexpr auto trianglesPerBox = 12;
        const auto inView =
            Trees {treeAt({0.f, 0.f, -10.f}), treeAt({500.f, 0.f, -10.f})};
        const auto behind = Trees {treeAt({0.f, 0.f, 10.f})};
        const auto beside = Trees {treeAt({500.f, 0.f, -10.f})};

        auto view = TreeView {samples, {boxForm()}};
        view.setTiles({behind, inView, {}, beside});
        const auto image = view.imageLooking(north);
        const auto& drawn = view.trees.lastDrawn();

        check(isGreen(image.at(middle, middle)));
        check(view.trees.treeCount() == 4);
        check(drawn.tiles == 1);
        check(drawn.nearTrees == 2);
        check(drawn.farTrees == 2);
        check(drawn.triangles == 4 * trianglesPerBox);

        view.setTiles({behind, beside});
        check(isUntouched(view.imageLooking(north).at(middle, middle)));
        check(drawn.tiles == 0);
        check(drawn.drawCalls == 0);
    });

auto tTreeOverlap = test("TreeRenderer/aTreeWhoseFootIsOutOfViewStillShows") =
    withSamples(
        [](int samples)
        {
            auto view = TreeView {samples, {boxForm({0.f, 5.f, 0.f})}};
            auto tree = treeAt({0.f, -20.f, -10.f});
            tree.scale = {1.f, 4.f, 1.f};
            view.setTiles({{tree}});

            check(isGreen(view.imageLooking(north).at(middle, middle)));
        });

auto tTreeJoining = test("TreeRenderer/neighbouringTilesShareADrawCall") =
    withSamples(
        [](int samples)
        {
            const auto left = Trees {treeAt({-3.f, 0.f, 0.f})};
            const auto right = Trees {treeAt({3.f, 0.f, 0.f})};
            const auto away = Trees {treeAt({500.f, 0.f, 0.f})};

            auto view = TreeView {samples, {boxForm()}};

            auto drawCallsFor = [&](const Vector<Trees>& tiles)
            {
                view.setTiles(tiles);
                const auto map = mapOf(view);
                check(isGreen(onMap(map, -3.f, 0.f)));
                check(isGreen(onMap(map, 3.f, 0.f)));
                return view.trees.lastDrawn().drawCalls;
            };

            check(drawCallsFor({left, right, away}) == 1);
            check(drawCallsFor({left, away, right}) == 2);
        });

auto tTreeDepth = test("TreeRenderer/aMeshHidesATreeBehindItOnly") = withSamples(
    [](int samples)
    {
        auto view = TreeView {samples, {boxForm()}};
        view.meshes.add(boxAt({0.f, 0.f, -10.f}, 1.f, Color::red()));

        view.setTiles({{treeAt({0.f, 0.f, -15.f})}});
        check(isRed(view.imageLooking(north).at(middle, middle)));

        view.setTiles({{treeAt({0.f, 0.f, -5.f})}});
        check(isGreen(view.imageLooking(north).at(middle, middle)));
    });

auto tTreeBytes = test("TreeRenderer/gpuBytesCoverTreesAndTemplates") = withSamples(
    [](int samples)
    {
        auto view = TreeView {samples, {boxForm()}};
        const auto withoutTrees = view.trees.gpuBytes();
        check(withoutTrees > 0);

        view.setTiles({{treeAt({}), treeAt({})}, {treeAt({})}});
        check(view.trees.gpuBytes() == withoutTrees + 3 * 40);

        view.setTiles({});
        check(view.trees.gpuBytes() == withoutTrees);
        check(isUntouched(mapOf(view).at(middle, middle)));
    });
} // namespace
} // namespace TreeRendererTests
