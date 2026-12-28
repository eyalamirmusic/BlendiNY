#include "LeafyTrees.h"

#include "TreeCrowns.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <utility>

namespace blendiny::Shapes
{
using eacp::Maths::cross;
using eacp::Maths::dot;
using eacp::Maths::length;
using eacp::Maths::normalize;
using World::CrownForm;

namespace
{
// The number of limbs and the turn between them are from city/trees.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto numLimbs = 10;
constexpr auto turnBetweenLimbs = 2.399f;

constexpr auto up = Vec3 {0.f, 1.f, 0.f};

struct WoodPoint
{
    Vec3 position;
    float radius = 0.f;
};

struct Wood
{
    int sides = 3;

    // From 0 for smooth bark to 1 for an old trunk.
    float furrows = 0.f;
};

struct Habit
{
    // Metres that a limb climbs for each metre outwards.
    float climb = 0.7f;

    // The share of the crown's height over which limbs leave the trunk.
    float forkedShare = 0.55f;
};

Habit habitOf(CrownForm form)
{
    switch (form)
    {
        case CrownForm::OpenFan:
            return {0.62f, 0.4f};
        case CrownForm::Upright:
            return {1.15f, 0.68f};
        case CrownForm::Broad:
            return {0.5f, 0.5f};
        case CrownForm::Ordinary:
            break;
    }

    return {0.85f, 0.55f};
}

class LeafyTree
{
public:
    explicit LeafyTree(CrownForm form)
        : limits(treeFormLimits(form))
        , habit(habitOf(form))
        , clumps(crownClumpsOf(form))
        , random({(float) form + 3.f, 11.f})
    {
    }

    TreeMesh grow()
    {
        addTrunk();

        for (auto limb = 0; limb < numLimbs; ++limb)
            addLimb(limb);

        for (auto& clump: clumps)
        {
            addOuterCards(clump);
            addInnerCards(clump);
        }

        return std::move(mesh);
    }

private:
    float between(float lowest, float highest)
    {
        return std::lerp(lowest, highest, (float) random.next());
    }

    Vec3 anyDirection()
    {
        auto height = between(-1.f, 1.f);
        auto angle = between(0.f, eacp::Maths::twoPi);
        auto level = std::sqrt(1.f - height * height);
        return {level * std::cos(angle), height, level * std::sin(angle)};
    }

    float crownHeight() const { return limits.crownTop - limits.trunkTop; }

    Vec3 leaderAt(float shareOfCrown) const
    {
        constexpr auto sway = 0.16f;
        auto bend = std::max(shareOfCrown, 0.f);

        return {sway * std::sin(5.f * bend),
                limits.trunkTop + shareOfCrown * crownHeight(),
                sway * (std::cos(4.f * bend) - 1.f)};
    }

    static float leaderRadiusAt(float shareOfCrown)
    {
        return std::lerp(0.1f, 0.018f, std::sqrt(shareOfCrown));
    }

    void addTrunk()
    {
        constexpr auto trunkWood = Wood {9, 1.f};
        constexpr auto leaderTop = 0.8f;
        constexpr auto numLeaderPieces = 5;

        auto points = eacp::Vector<WoodPoint> {};

        for (auto height: {-rootDepth, 0.6f, 1.3f, limits.trunkTop})
            points.add({{0.f, height, 0.f}, trunkRadiusAt(height)});

        for (auto piece = 1; piece <= numLeaderPieces; ++piece)
        {
            auto share = leaderTop * (float) piece / (float) numLeaderPieces;
            points.add({leaderAt(share), leaderRadiusAt(share)});
        }

        addWood(points, trunkWood);
    }

    void addLimb(int limb)
    {
        constexpr auto numPieces = 5;
        constexpr auto lowestFork = -0.03f;

        auto share = (float) limb / (float) numLimbs;
        auto bearing = turnBetweenLimbs * (float) limb + between(0.f, 0.6f);
        auto outwards = Vec3 {std::cos(bearing), 0.f, std::sin(bearing)};
        auto fork = std::lerp(lowestFork, habit.forkedShare, share);
        auto root = leaderAt(fork);

        auto direction =
            normalize(outwards + up * (habit.climb * between(0.8f, 1.3f)));
        auto reach = 0.86f * reachInsideCrown(root, direction);
        auto tip = root + direction * reach;
        auto bend = root + outwards * (0.42f * reach) + up * (0.2f * reach)
                    + anyDirection() * (0.09f * reach);

        auto rootRadius = std::min(std::lerp(0.074f, 0.03f, share),
                                   0.8f * leaderRadiusAt(std::max(fork, 0.f)));
        auto points = eacp::Vector<WoodPoint> {};

        for (auto piece = 0; piece <= numPieces; ++piece)
        {
            auto along = (float) piece / (float) numPieces;
            auto towardsBend = eacp::Maths::lerp(root, bend, along);
            auto towardsTip = eacp::Maths::lerp(bend, tip, along);
            auto position = eacp::Maths::lerp(towardsBend, towardsTip, along);
            points.add({position, std::lerp(rootRadius, 0.012f, std::sqrt(along))});

            if (piece > 0)
                twigRoots.add(points.back());
        }

        addWood(points, {5, 0.6f});
    }

    float reachInsideCrown(const Vec3& root, const Vec3& direction) const
    {
        constexpr auto step = 0.1f;
        constexpr auto longest = 8.f;
        auto reach = 1.f;

        for (auto distance = step; distance < longest; distance += step)
            if (shallowestDepthOf(root + direction * distance) < 1.f)
                reach = distance;

        return reach;
    }

    float shallowestDepthOf(const Vec3& point) const
    {
        auto depth = clumps[0].depthOf(point);

        for (auto& clump: clumps)
            depth = std::min(depth, clump.depthOf(point));

        return depth;
    }

    bool isInsideAnother(const CrownClump& clump, const Vec3& point) const
    {
        constexpr auto hiddenDepth = 0.74f;

        return std::ranges::any_of(
            clumps,
            [&](const CrownClump& other)
            { return &other != &clump && other.depthOf(point) < hiddenDepth; });
    }

    template <typename Use>
    void scatterOver(const CrownClump& clump,
                     float depth,
                     float perSquareMetre,
                     Use use)
    {
        constexpr auto goldenTurn = 2.3999632f;

        auto extent = clump.extent * depth;
        auto area = 2.f * eacp::Maths::twoPi
                    * std::pow(extent.x * extent.y * extent.z, 2.f / 3.f);
        auto count = (int) std::ceil(area * perSquareMetre);

        for (auto index = 0; index < count; ++index)
        {
            auto height = 1.f - 2.f * ((float) index + 0.5f) / (float) count;
            auto level = std::sqrt(1.f - height * height);
            auto angle = goldenTurn * (float) index + clump.phase;
            auto direction =
                Vec3 {level * std::cos(angle), height, level * std::sin(angle)};
            auto point = clump.centre + direction * extent * between(0.94f, 1.06f);

            if (!isInsideAnother(clump, point))
                use(point);
        }
    }

    void addOuterCards(const CrownClump& clump)
    {
        constexpr auto depth = 0.84f;
        constexpr auto cardsPerSquareMetre = 2.4f;
        auto cards = 0;

        scatterOver(clump,
                    depth,
                    cardsPerSquareMetre,
                    [&](const Vec3& point)
                    {
                        auto stalk = addCard(clump, point, 1.f);

                        if (cards++ % 2 == 0)
                            addTwigTo(stalk);
                    });
    }

    void addInnerCards(const CrownClump& clump)
    {
        constexpr auto depth = 0.5f;
        constexpr auto cardsPerSquareMetre = 1.1f;
        constexpr auto innerShade = 0.95f;

        scatterOver(clump,
                    depth,
                    cardsPerSquareMetre,
                    [&](const Vec3& point) { addCard(clump, point, innerShade); });
    }

    // Returns the end that its twig holds.
    Vec3 addCard(const CrownClump& clump, const Vec3& middle, float shade)
    {
        constexpr auto lean = 0.75f;
        constexpr auto droop = 0.14f;
        constexpr auto fold = 0.13f;
        constexpr auto narrowing = 0.92f;

        auto outwards = clump.normalAt(middle);
        auto front = normalize(outwards + anyDirection() * lean);
        auto wanted = anyDirection() * 0.8f + outwards * 0.5f + up * 0.15f;
        auto forward = normalize(wanted - front * dot(wanted, front));
        auto sideways = cross(forward, front);

        auto size = between(0.95f, 1.45f);
        auto halfWidth = 0.5f * size * narrowing;
        auto stalk = middle - forward * (0.5f * size);
        auto tip = stalk + forward * size - front * (droop * size);
        auto ownShade = shade * between(0.86f, 1.12f);
        auto first = (std::uint32_t) mesh.vertices.size();

        for (auto end: {0.f, 1.f})
            for (auto side: {-1.f, 0.f, 1.f})
            {
                auto position = eacp::Maths::lerp(stalk, tip, end)
                                + sideways * (side * halfWidth)
                                - front * (std::abs(side) * fold * size);
                addLeafVertex(clump,
                              insideLimits(position),
                              front,
                              ownShade,
                              {0.5f + 0.5f * side, end});
            }

        for (auto half: {0u, 1u})
        {
            auto low = first + half;
            auto high = low + 3;
            addTriangle(low, low + 1, high + 1);
            addTriangle(low, high + 1, high);
        }

        return stalk;
    }

    void addLeafVertex(const CrownClump& clump,
                       const Vec3& position,
                       const Vec3& front,
                       float shade,
                       const eacp::Maths::Vec2& place)
    {
        constexpr auto shareOfOwnFront = 0.22f;
        constexpr auto darkest = 0.26f;

        auto outwards = clump.normalAt(position);
        auto normal = normalize(eacp::Maths::lerp(outwards, front, shareOfOwnFront));
        auto onSurface =
            clump.centre
            + (position - clump.centre) / std::max(clump.depthOf(position), 0.3f);
        auto shaded = shade * leafShade(onSurface, outwards, limits);

        mesh.vertices.add({position,
                           normal,
                           std::clamp(shaded, darkest, 1.f),
                           TreePart::Leaf,
                           place});
    }

    Vec3 insideLimits(const Vec3& point) const
    {
        auto fromAxis = std::hypot(point.x, point.z);
        auto shrink = std::min(limits.crownRadius / std::max(fromAxis, 0.01f), 1.f);

        return {point.x * shrink,
                std::clamp(point.y, limits.trunkTop, limits.crownTop),
                point.z * shrink};
    }

    void addTwigTo(const Vec3& stalk)
    {
        constexpr auto shortest = 0.2f;
        constexpr auto longest = 2.2f;
        constexpr auto thickest = 0.016f;
        constexpr auto deepEnoughToHideIt = 0.88f;

        if (shallowestDepthOf(stalk) > deepEnoughToHideIt)
            return;

        auto nearest = std::ranges::min_element(
            twigRoots,
            {},
            [&](const WoodPoint& root) { return length(root.position - stalk); });
        auto distance = length(nearest->position - stalk);

        if (distance < shortest || distance > longest)
            return;

        auto points = std::array {
            WoodPoint {nearest->position, std::min(nearest->radius, thickest)},
            WoodPoint {stalk, 0.005f}};
        addWood(points, {3, 0.f});
    }

    void addWood(std::span<const WoodPoint> points, const Wood& wood)
    {
        auto first = (std::uint32_t) mesh.vertices.size();
        auto ringSize = (std::uint32_t) wood.sides + 1;
        auto sideways = Vec3 {1.f, 0.f, 0.f};

        for (auto index = std::size_t {0}; index < points.size(); ++index)
        {
            auto& [position, radius] = points[index];
            auto& before = points[index > 0 ? index - 1 : 0];
            auto& after = points[std::min(index + 1, points.size() - 1)];
            auto along = normalize(after.position - before.position);

            if (std::abs(dot(sideways, along)) > 0.95f)
                sideways = {0.f, 0.f, 1.f};

            sideways = normalize(sideways - along * dot(sideways, along));
            auto across = cross(along, sideways);
            auto shade = trunkShadeAt(position.y, limits.trunkTop);

            for (auto side = 0; side <= wood.sides; ++side)
            {
                auto turn = directionAround(side, wood.sides);
                auto outwards = sideways * turn.x + across * turn.z;
                auto around = (float) side / (float) wood.sides;
                mesh.vertices.add({position + outwards * radius,
                                   outwards,
                                   shade,
                                   TreePart::Trunk,
                                   {around, wood.furrows}});
            }
        }

        for (auto ring = 0u; ring + 1 < points.size(); ++ring)
            for (auto side = 0u; side + 1 < ringSize; ++side)
            {
                auto low = first + ring * ringSize + side;
                auto high = low + ringSize;
                addTriangle(low, low + 1, high + 1);
                addTriangle(low, high + 1, high);
            }
    }

    void addTriangle(std::uint32_t a, std::uint32_t b, std::uint32_t c)
    {
        mesh.indices.add(a);
        mesh.indices.add(b);
        mesh.indices.add(c);
    }

    TreeFormLimits limits;
    Habit habit;
    eacp::Vector<CrownClump> clumps;
    TreeRandom random;
    TreeMesh mesh;
    eacp::Vector<WoodPoint> twigRoots;
};
} // namespace

TreeMesh leafyTreeTemplateOf(CrownForm form)
{
    return LeafyTree {form}.grow();
}
} // namespace blendiny::Shapes
