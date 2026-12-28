#include "SteppedTier.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Landmarks
{
namespace
{
eacp::Vector<int> stripsFrom(std::string_view digits)
{
    auto strips = eacp::Vector<int> {};

    for (auto digit: digits)
        strips.add(digit - '0');

    return strips;
}

struct SteppedOutline
{
    void addFace(World::PointXZ from, Face face)
    {
        outline.add({centre.x + from.x * side, centre.z + from.z * side});
        faces.add(std::move(face));
    }

    void addStep(float x, float fromDepth, float toDepth)
    {
        // The step from which a side wall has windows, in Blendi's
        // districts/empire.js, MIT License, Copyright (c) 2026 Blendi. See
        // THIRD_PARTY.md.
        constexpr auto deepestBlankStep = 2.5f;

        if (fromDepth == toDepth)
            return;

        if (std::abs(toDepth - fromDepth) > deepestBlankStep)
            addFace({x, fromDepth}, {.strips = {1}});
        else
            addFace({x, fromDepth}, {.frontage = Shapes::Frontage::partyWall});
    }

    // The south half, or turned half way round, the north one.
    void addHalf(const eacp::Vector<Block>& blocks, std::string_view endStrips)
    {
        for (auto index = blocks.size() - 1; index > 0; --index)
        {
            auto& block = blocks[index];
            auto& inner = blocks[index - 1];
            auto strips = stripsFrom(block.strips);
            std::ranges::reverse(strips);

            addFace({-block.halfWidth, block.halfDepth},
                    {.strips = std::move(strips)});
            addStep(-inner.halfWidth, block.halfDepth, inner.halfDepth);
        }

        auto& middle = blocks.front();
        addFace({-middle.halfWidth, middle.halfDepth},
                {.strips = stripsFrom(middle.strips)});

        for (auto index = 1; index < blocks.size(); ++index)
        {
            auto& block = blocks[index];
            auto& inner = blocks[index - 1];

            addStep(inner.halfWidth, inner.halfDepth, block.halfDepth);
            addFace({inner.halfWidth, block.halfDepth},
                    {.strips = stripsFrom(block.strips)});
        }

        auto& last = blocks.back();
        addFace({last.halfWidth, last.halfDepth}, {.strips = stripsFrom(endStrips)});
    }

    World::PointXZ centre;
    float side = 1.f;
    World::Ring outline {};
    eacp::Vector<Face> faces {};
};
} // namespace

Tier steppedTier(World::PointXZ centre,
                 const eacp::Vector<Block>& blocks,
                 std::string_view endStrips)
{
    auto stepped = SteppedOutline {.centre = centre};
    stepped.addHalf(blocks, endStrips);
    stepped.side = -1.f;
    stepped.addHalf(blocks, endStrips);

    auto tier = Tier {};
    tier.outline = std::move(stepped.outline);
    tier.faces = std::move(stepped.faces);
    return tier;
}
} // namespace blendiny::Landmarks
