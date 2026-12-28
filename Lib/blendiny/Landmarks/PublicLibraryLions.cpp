#include "PublicLibrary.h"

#include "LionCarving.h"
#include "TierStack.h"

// From districts/librarySculpture.js in Blendi's Manhattan, MIT License, Copyright
// (c) 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks::PublicLibrary
{
namespace
{
constexpr auto lionAxis = 16.78f;
constexpr auto lionCentre = 64.936f;

constexpr auto roseStone = Shapes::SrgbColour {0xe6, 0xd9, 0xca};
constexpr auto topOfPedestal = Shapes::SrgbColour {0xe0, 0xcc, 0xbb};
constexpr auto tabletStone = Shapes::SrgbColour {0xc6, 0xc3, 0xbc};

struct Moulding
{
    float height = 0.f;
    float halfWidth = 0.f;
    float halfDepth = 0.f;
};

// From the bottom up.
void addMouldings(eacp::Vector<Solid>& solids,
                  std::initializer_list<Moulding> mouldings,
                  Shapes::SrgbColour colour)
{
    auto ringOf = [](const Moulding& moulding)
    {
        return Towers::block(-moulding.halfWidth,
                             -moulding.halfDepth,
                             moulding.halfWidth,
                             moulding.halfDepth);
    };

    for (auto* upper = mouldings.begin() + 1; upper != mouldings.end(); ++upper)
    {
        auto* lower = upper - 1;
        solids.add({.shape = Frustum {.bottom = lower->height,
                                      .top = upper->height,
                                      .lower = ringOf(*lower),
                                      .upper = ringOf(*upper)},
                    .colour = colour});
    }
}

// On two opposite sides, each this far from the axis.
void addTablets(eacp::Vector<Solid>& solids,
                float wall,
                float halfWidth,
                float firstTurn)
{
    constexpr auto middle = 2.407f;
    constexpr auto halfHeight = 0.544f;
    constexpr auto border = 0.075f;
    constexpr auto behind = 0.05f;

    auto addPart = [&](float across,
                       float height,
                       float width,
                       float rise,
                       float outwards,
                       Shapes::SrgbColour colour)
    {
        solids.add({.shape = box({across, height, wall + (outwards - behind) * 0.5f},
                                 {width, rise, outwards + behind}),
                    .colour = colour,
                    .copies = 2,
                    .firstTurn = firstTurn});
    };

    addPart(0.f,
            middle,
            2.f * (halfWidth - border),
            2.f * (halfHeight - border),
            0.011f,
            tabletStone);

    for (auto side: {-1.f, 1.f})
    {
        addPart(side * (halfWidth - border * 0.5f),
                middle,
                border,
                2.f * halfHeight,
                0.044f,
                roseStone);
        addPart(0.f,
                middle + side * (halfHeight - border * 0.5f),
                2.f * (halfWidth - border),
                border,
                0.044f,
                roseStone);
    }
}

void addPedestal(eacp::Vector<Solid>& solids)
{
    constexpr auto quarterTurn = LibertySculpt::fullTurn * 0.25f;
    constexpr auto halfWidth = 0.78f;
    constexpr auto halfDepth = 1.727f;

    addBlocks(
        solids,
        {{{0.f, 0.48f, 0.f}, {1.924f, 2.16f, 3.898f}, mist},
         {{0.f, 2.42f, 0.f}, {2.f * halfWidth, 1.3f, 2.f * halfDepth}, roseStone}});

    addMouldings(solids,
                 {{1.29f, 0.954f, 1.937f},
                  {1.32f, 0.987f, 1.961f},
                  {1.442f, 0.982f, 1.956f},
                  {1.511f, 0.919f, 1.884f},
                  {1.61f, 0.901f, 1.867f},
                  {1.654f, 0.882f, 1.846f},
                  {1.722f, 0.799f, 1.749f},
                  {1.782f, 0.784f, 1.73f}},
                 roseStone);
    addMouldings(solids,
                 {{2.993f, 0.775f, 1.708f},
                  {3.012f, 0.813f, 1.759f},
                  {3.124f, 0.797f, 1.756f},
                  {3.21f, 0.876f, 1.813f},
                  {3.256f, 0.887f, 1.817f},
                  {3.303f, 0.954f, 1.892f},
                  {3.381f, 0.978f, 1.917f},
                  {3.589f, 0.995f, 1.939f},
                  {3.619f, 0.896f, 1.865f},
                  {3.647f, 0.806f, 1.786f},
                  {3.745f, 0.784f, 1.773f}},
                 roseStone);
    addMouldings(solids,
                 {{3.745f, 0.784f, 1.773f},
                  {4.034f, 0.784f, 1.773f},
                  {4.064f, 0.763f, 1.754f}},
                 topOfPedestal);

    addTablets(solids, halfDepth, 0.682f, 0.f);
    addTablets(solids, halfWidth, 1.618f, quarterTurn);
}

SolidGroup guardian(float side)
{
    auto group =
        SolidGroup {.places = {{{side * lionAxis, lionCentre}, 0.f}}, .solids = {}};
    addPedestal(group.solids);

    auto carver = LionCarving::Carver {.solids = group.solids, .lion = side};
    LionCarving::carveBody(carver);
    LionCarving::carveHead(carver);
    LionCarving::carveMane(carver);

    return group;
}
} // namespace

void addLions(Landmark& landmark)
{
    constexpr auto halfWidth = 1.159f;
    constexpr auto halfDepth = 2.149f;

    for (auto side: {-1.f, 1.f})
    {
        landmark.solidGroups.add(guardian(side));

        auto middle = side * lionAxis;
        landmark.streetWalls.add(Towers::block(middle - halfWidth,
                                               lionCentre - halfDepth,
                                               middle + halfWidth,
                                               lionCentre + halfDepth));
    }
}
} // namespace blendiny::Landmarks::PublicLibrary
