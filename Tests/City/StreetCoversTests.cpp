#include <blendiny/City/StreetCovers.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

using namespace nano;

namespace StreetCoversTests
{
using namespace blendiny;

struct SohoCovers
{
    World::Soho soho = World::Soho::embedded();
    World::Terrain terrain = World::Terrain::embedded();
    eacp::Vector<Render::CoverMesh> meshes = City::sohoCoverMeshes(soho, terrain);
};

const SohoCovers& sohoCovers()
{
    static const auto instance = SohoCovers {};
    return instance;
}

auto tBlocks = test("StreetCovers/everyBlockHasSome") = []
{
    check(sohoCovers().meshes.size() == sohoCovers().soho.blocks.size());

    for (auto& mesh: sohoCovers().meshes)
    {
        check(!mesh.vertices.empty());
        check(mesh.indices.size() % 3 == 0);
    }
};

// The shader lifts them by 12 mm in the depth test, and the slabs by 6 mm.
auto tHeight = test("StreetCovers/lieOnTheRoadOrTheSidewalk") = []
{
    constexpr auto roadLevel = -0.145f;
    constexpr auto sidewalkLevel = 0.f;
    constexpr auto tolerance = 0.004f;
    auto furthest = 0.f;

    for (auto& mesh: sohoCovers().meshes)
        for (auto& vertex: mesh.vertices)
        {
            auto [x, y, z] = vertex.position;
            auto level = y - sohoCovers().terrain.heightAt({x, z});
            furthest = std::max(furthest,
                                std::min(std::abs(level - roadLevel),
                                         std::abs(level - sidewalkLevel)));
        }

    check(furthest < tolerance);
};
} // namespace StreetCoversTests
