#include "Common.h"

#include <blendiny/Bridges/GeorgeWashingtonTowers.h>
#include <blendiny/Landmarks/SolidShapes.h>

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <array>

namespace GeorgeWashingtonTowersTests
{
using namespace BridgeTestTools;
using eacp::LOG;
using Shapes::RoofDetailMesh;

const Bridge& wholeBridge()
{
    return bridges()[2];
}

Bridge towersAlone()
{
    auto bridge = wholeBridge();
    bridge.footprints.clear();

    for (auto& piece: bridge.pieces)
        piece.solids.clear();

    Bridges::addGeorgeWashingtonTowers(bridge);
    return bridge;
}

// One for each tower, from Manhattan on.
const eacp::Vector<RoofDetailMesh>& towerMeshes()
{
    static const auto meshes = []
    {
        auto all = eacp::Vector<RoofDetailMesh> {};
        auto towers = towersAlone();

        for (auto& piece: towers.pieces)
        {
            if (piece.solids.empty())
                continue;

            auto mesh = RoofDetailMesh {};
            Landmarks::addSolids(mesh, piece.solids, towers.frame);
            all.add(std::move(mesh));
        }

        return all;
    }();

    return meshes;
}

std::array<float, 2> towerStations()
{
    auto& ends = wholeBridge().ends;
    return {ends.nearTower, ends.farTower};
}

auto tTops =
    test("GeorgeWashingtonTowers/theyReachFromBelowTheGroundToTheirTops") = []
{
    check(towerMeshes().size() == 2);

    for (auto& mesh: towerMeshes())
    {
        auto heightOf = [](auto& vertex) { return vertex.position.y; };
        auto [lowest, highest] =
            std::ranges::minmax_element(mesh.vertices, {}, heightOf);

        LOG("A tower has ",
            mesh.indices.size() / 3,
            " triangles and reaches from ",
            lowest->position.y,
            " to ",
            highest->position.y);
        check(std::abs(highest->position.y - 184.1f) < 0.01f);
        check(lowest->position.y < -4.f);
    }
};

auto tFootings = test("GeorgeWashingtonTowers/theirFootingsRiseFromTheGround") = []
{
    auto towers = towersAlone();
    check(towers.footprints.size() == 4);

    for (auto& footing: towers.footprints)
        for (auto along: {-0.5f, 0.5f})
            for (auto across: {-0.5f, 0.5f})
            {
                auto ground = manhattan().heightAt(
                    towers.worldAt(footing.offset + across * footing.width,
                                   footing.station + along * footing.length));

                LOG("Footing at ", footing.station, ": the ground is at ", ground);
                check(ground > -4.f && ground < footing.top);
            }
};

// Seen along the bridge.
struct Opening
{
    float halfWidth = 0.f;
    float bottom = 0.f;
    float top = 0.f;
};

struct SeenPoint
{
    float offset = 0.f;
    float height = 0.f;
};

using Outline = eacp::Vector<SeenPoint>;

// `depthOf` is how far inside the edge a point is.
template <typename DepthOf>
Outline cutAtEdge(const Outline& outline, const DepthOf& depthOf)
{
    auto inside = Outline {};

    for (auto index = 0; index < outline.size(); ++index)
    {
        auto from = outline[index];
        auto to = outline[(index + 1) % outline.size()];
        auto fromDepth = depthOf(from);
        auto toDepth = depthOf(to);

        if (fromDepth > 0.f)
            inside.add(from);

        if ((fromDepth > 0.f) != (toDepth > 0.f))
        {
            auto share = fromDepth / (fromDepth - toDepth);
            inside.add({std::lerp(from.offset, to.offset, share),
                        std::lerp(from.height, to.height, share)});
        }
    }

    return inside;
}

bool reachesInto(const Opening& opening, Outline outline)
{
    outline =
        cutAtEdge(outline, [&](auto& at) { return opening.halfWidth - at.offset; });
    outline =
        cutAtEdge(outline, [&](auto& at) { return opening.halfWidth + at.offset; });
    outline =
        cutAtEdge(outline, [&](auto& at) { return at.height - opening.bottom; });
    outline = cutAtEdge(outline, [&](auto& at) { return opening.top - at.height; });
    return !outline.empty();
}

int numTrianglesIn(const RoofDetailMesh& mesh, const Opening& opening)
{
    auto numInside = 0;

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto outline = Outline {};

        for (auto corner = 0; corner < 3; ++corner)
        {
            auto [x, height, z] =
                mesh.vertices[(int) mesh.indices[first + corner]].position;
            outline.add({placeOn(wholeBridge(), {x, z}).offset, height});
        }

        numInside += reachesInto(opening, outline);
    }

    return numInside;
}

auto tRoads = test("GeorgeWashingtonTowers/theRoadsAndPathsPassClearThrough") = []
{
    constexpr auto kerb = 15.23f;
    constexpr auto pathEdge = 18.095f;
    constexpr auto overATruck = 6.f;
    constexpr auto overAWalker = 2.8f;

    for (auto index = 0; index < towerMeshes().size(); ++index)
    {
        auto& bridge = wholeBridge();
        auto& mesh = towerMeshes()[index];
        auto station = towerStations()[(std::size_t) index];
        auto lower = bridge.road.heightAt(station);
        auto upper = bridge.upperRoadAt(station);

        check(numTrianglesIn(mesh, {bridge.halfWidth, lower - 0.1f, upper}) == 0);
        check(numTrianglesIn(mesh, {pathEdge, upper, upper + overAWalker}) == 0);
        check(numTrianglesIn(mesh, {kerb, upper, upper + overATruck}) == 0);
        check(numTrianglesIn(mesh, {kerb, upper, upper + 20.f}) > 0);
    }
};
} // namespace GeorgeWashingtonTowersTests
