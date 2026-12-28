#include <blendiny/Landmarks/LandmarkShape.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Shapes/Rings.h>

#include <EACPModels/Maths/Bounds.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

namespace ChryslerTests
{
using namespace nano;
using namespace blendiny;
using Landmarks::Tier;
using Shapes::Vec3;
using World::PointXZ;

constexpr auto wingsTier = 2;
constexpr auto secondSetbackTier = 4;
constexpr auto overTheCourtsTier = 5;
constexpr auto shaftTier = 8;
constexpr auto highestShaftTier = 9;
constexpr auto shaftTop = 214.7f;

const Landmarks::Landmark& chrysler()
{
    return *Landmarks::findLandmark(1036156);
}

bool isNear(float a, float b, float tolerance = 0.001f)
{
    return std::abs(a - b) < tolerance;
}

struct Building
{
    Building() { shape.addTo(mesh, records, 0); }

    World::Terrain terrain = World::Terrain::embedded();
    Landmarks::LandmarkShape shape {chrysler(), terrain};
    Shapes::BuildingMesh mesh;
    eacp::Vector<Shapes::WallRecord> records;
    float base = terrain.heightAt(chrysler().frame.centre);
};

auto tStack = test("Chrysler/everyTierStandsOnTheOneBelow") = []
{
    auto& tiers = chrysler().tiers;
    check(tiers.front().bottom == 0.f);
    check(tiers[highestShaftTier].top == shaftTop);

    for (auto index = highestShaftTier + 1; index < tiers.size(); ++index)
    {
        auto& roof = tiers[highestShaftTier];
        check(tiers[index].bottom == shaftTop);
        check(tiers[index].firstStorey == roof.firstStorey + roof.storeys);

        for (auto corner: tiers[index].outline)
            check(Shapes::isInside(roof.outline, corner));
    }

    for (auto index = 1; index <= highestShaftTier; ++index)
    {
        auto& lower = tiers[index - 1];
        auto& upper = tiers[index];
        check(upper.bottom == lower.top);
        check(upper.firstStorey == lower.firstStorey + lower.storeys);

        if (index == overTheCourtsTier)
            continue;

        for (auto corner: upper.outline)
            check(Shapes::isInside(lower.outline, corner)
                  || std::ranges::any_of(lower.outline,
                                         [&](PointXZ other)
                                         {
                                             return isNear(corner.x, other.x)
                                                    && isNear(corner.z, other.z);
                                         }));
    }
};

auto tCourts = test("Chrysler/lightCourtsAreOpenOnBothSidesOfTheBar") = []
{
    constexpr auto outsideTheBar = 15.f;
    auto& tiers = chrysler().tiers;

    for (auto index = wingsTier; index <= secondSetbackTier; ++index)
        for (auto side: {-1.f, 1.f})
        {
            auto& outline = tiers[index].outline;

            for (auto across: {-8.f, 0.f, 8.f})
                check(!Shapes::isInside(outline, {side * outsideTheBar, across}));

            check(Shapes::isInside(outline, {side * outsideTheBar, 10.f}));
            check(Shapes::isInside(outline, {side * outsideTheBar, -10.f}));
            check(Shapes::isInside(outline, {side * 13.f, 0.f}));
        }

    for (auto side: {-1.f, 1.f})
        check(Shapes::isInside(tiers[overTheCourtsTier].outline,
                               {side * outsideTheBar, 0.f}));
};

auto tCeilings = test("Chrysler/theCourtsHaveCeilings") = []
{
    constexpr auto foot = 89.55f;
    auto building = Building {};
    auto mesh = Shapes::RoofDetailMesh {};
    Landmarks::addSolids(mesh, chrysler(), building.terrain);

    auto isCovered = [&](PointXZ local)
    {
        auto point = chrysler().frame.toWorld(local);

        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto corner = [&](int index)
            { return mesh.vertices[(int) mesh.indices[first + index]]; };

            auto a = corner(0);

            if (a.normal.y > -0.99f
                || !isNear(a.position.y, building.base + foot, 0.06f))
                continue;

            auto side = [&](int from, int to)
            {
                auto start = corner(from).position;
                auto end = corner(to).position;
                return (end.x - start.x) * (point.z - start.z)
                       - (end.z - start.z) * (point.x - start.x);
            };

            auto [least, most] = std::minmax({side(0, 1), side(1, 2), side(2, 0)});

            if (least >= 0.f || most <= 0.f)
                return true;
        }

        return false;
    };

    for (auto side: {-1.f, 1.f})
        for (auto x: {13.8f, 16.f, 19.f})
            for (auto z: {-8.9f, 0.3f, 8.9f})
                check(isCovered({side * x, z}));
};

auto tStrips = test("Chrysler/everyFaceOfTheShaftHasThreeStrips") = []
{
    auto building = Building {};
    auto& shaft = chrysler().tiers[shaftTier];
    check(isNear(shaft.top - shaft.bottom, 96.7f));

    auto stripsByFacing = std::map<std::pair<int, int>, eacp::Vector<float>> {};
    auto turn = chrysler().frame.turn;

    for (auto index = 0; index < building.records.size(); ++index)
    {
        auto& record = building.records[index];

        if ((int) record.building != shaftTier)
            continue;

        auto& normal = building.mesh.wallVertices[index * 4];
        auto east =
            normal.normalX * std::cos(turn) - normal.normalZ * std::sin(turn);
        auto south =
            normal.normalX * std::sin(turn) + normal.normalZ * std::cos(turn);
        auto& strips =
            stripsByFacing[{(int) std::lround(east), (int) std::lround(south)}];

        check(record.elevation == 0 || record.elevation == 2);
        check(record.floors == 29);

        if (record.elevation == 2)
            strips.add(record.width);
    }

    check(stripsByFacing.size() == 4);

    for (auto& [facing, widths]: stripsByFacing)
    {
        check(widths.size() == 3);

        for (auto width: widths)
            check(isNear(width, 4.7f, 0.01f));
    }
};

auto tOutwards = test("Chrysler/wallsAreClosedAndFaceOutwards") = []
{
    auto building = Building {};
    auto& mesh = building.mesh;

    for (auto& tier: chrysler().tiers)
    {
        check(Shapes::twiceSignedArea(tier.outline) < 0.0);
        check(tier.faces.size() == tier.outline.size());
    }

    // Around every tier each wall starts where the last one ended.
    auto wall = 0;

    for (auto& tier: building.shape.prisms)
    {
        for (auto edge = 0; edge < tier.outline.size(); ++edge, ++wall)
        {
            auto from = tier.outline[edge];
            auto to = tier.outline[(edge + 1) % tier.outline.size()];
            auto& first = mesh.wallVertices[wall * 4];
            auto& second = mesh.wallVertices[wall * 4 + 1];

            check(first.x == from.x && first.z == from.z);
            check(second.x == to.x && second.z == to.z);

            constexpr auto outOfTheWall = 0.01f;
            auto beside =
                PointXZ {(from.x + to.x) * 0.5f + first.normalX * outOfTheWall,
                         (from.z + to.z) * 0.5f + first.normalZ * outOfTheWall};
            check(!Shapes::isInside(tier.outline, beside));

            auto a = Vec3 {first.x, first.y, first.z};
            auto b = Vec3 {second.x, second.y, second.z};
            auto& third = mesh.wallVertices[wall * 4 + 2];
            auto c = Vec3 {third.x, third.y, third.z};
            auto drawn = eacp::Maths::normalize(cross(b - a, c - a));
            check(dot(drawn, {first.normalX, 0.f, first.normalZ}) > 0.999f);
        }

        auto roofArea = 0.0;

        for (auto first = 0; first < mesh.roofIndices.size(); first += 3)
        {
            auto corner = [&](int index)
            { return mesh.roofVertices[(int) mesh.roofIndices[first + index]]; };

            if (corner(0).y != tier.top)
                continue;

            auto a = corner(0);
            auto b = corner(1);
            auto c = corner(2);
            roofArea +=
                std::abs((b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x));
        }

        auto expected = 0.0;

        for (auto& other: building.shape.prisms)
            if (other.top == tier.top)
                expected += std::abs(Shapes::twiceSignedArea(other.outline));

        check(std::abs(roofArea - expected) < expected * 0.001);
    }

    check(wall == mesh.walls.size());
};

auto tVaults = test("Chrysler/everyVaultRisesOutOfTheOneBelow") = []
{
    auto vaults = eacp::Vector<Landmarks::CrossVault> {};

    for (auto& solid: chrysler().solids)
        if (auto* vault = std::get_if<Landmarks::CrossVault>(&solid.shape))
        {
            check(solid.isMetal);
            vaults.add(*vault);
        }

    check(vaults.size() == 7);
    check(vaults.front().foot == shaftTop);

    for (auto index = 1; index < vaults.size(); ++index)
    {
        auto& lower = vaults[index - 1].arch;
        auto& [arch, foot, steps] = vaults[index];

        check(arch.halfWidth < lower.halfWidth);
        check(arch.top > lower.top);

        // At its corners the vault below is at its lowest.
        check(foot < lower.heightAt(arch.halfWidth) - 1.f);
    }

    constexpr auto needleFoot = 288.f;
    constexpr auto needleHalfWidth = 1.66f;
    check(vaults.back().arch.heightAt(needleHalfWidth) > needleFoot);
};

auto tTop = test("Chrysler/theNeedleEndsAtItsTip") = []
{
    constexpr auto tip = 318.9f;

    auto building = Building {};
    auto mesh = Shapes::RoofDetailMesh {};
    Landmarks::addSolids(mesh, chrysler(), building.terrain);
    auto bounds = EACPModels::Bounds {};

    for (auto& vertex: mesh.vertices)
        bounds.include(vertex.position);

    check(isNear(bounds.maximum.y, building.base + tip, 0.01f));
};

struct DrawnSolids
{
    DrawnSolids() { Landmarks::addSolids(mesh, chrysler(), building.terrain); }

    // The place is local, and the turn is from downtown towards east.
    bool reaches(PointXZ place, float height, float degrees, float forwards) const
    {
        constexpr auto tolerance = 0.3f;

        auto turn = eacp::Maths::radians(degrees);
        auto [x, z] = chrysler().frame.toWorld(
            Landmarks::Frame {place, turn}.toWorld({0.f, forwards}));
        auto end = Vec3 {x, building.base + height, z};

        return std::ranges::any_of(
            mesh.vertices,
            [&](auto& vertex)
            { return eacp::Maths::length(vertex.position - end) < tolerance; });
    }

    Building building;
    Shapes::RoofDetailMesh mesh;
};

auto tEagles = test("Chrysler/twoEaglesLookOutFromEveryFace") = []
{
    constexpr auto fromMiddle = 8.68f;
    constexpr auto beakTip = 214.75f;
    constexpr auto beakReach = 2.68f;

    auto solids = DrawnSolids {};

    for (auto side: {-1.f, 1.f})
    {
        auto across = side * fromMiddle;
        auto aside = side * 45.f;

        check(solids.reaches({across, 16.325f}, beakTip, aside, beakReach));
        check(
            solids.reaches({-across, -16.325f}, beakTip, 180.f + aside, beakReach));
        check(solids.reaches({13.75f, -across}, beakTip, 90.f + aside, beakReach));
        check(solids.reaches({-13.75f, across}, beakTip, 270.f + aside, beakReach));
    }
};

auto tCaps = test("Chrysler/aRadiatorCapLooksOutFromEveryCorner") = []
{
    constexpr auto noseHeight = 114.77f;
    constexpr auto noseReach = 1.25f;

    auto solids = DrawnSolids {};

    check(solids.reaches({16.4f, 19.f}, noseHeight, 45.f, noseReach));
    check(solids.reaches({16.4f, -19.f}, noseHeight, 135.f, noseReach));
    check(solids.reaches({-16.4f, -19.f}, noseHeight, 225.f, noseReach));
    check(solids.reaches({-16.4f, 19.f}, noseHeight, 315.f, noseReach));
};
} // namespace ChryslerTests
