#include <blendiny/Shapes/RoofFrame.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <optional>

using namespace nano;
using namespace blendiny;

namespace RoofFrameTests
{
using Shapes::Prism;
using Shapes::RoofFrame;
using Shapes::RoofItem;

constexpr auto numSeeds = 500;
constexpr auto itemSize = 3.0;
constexpr auto tolerance = 0.001f;

// Along the axes of the world, margin included.
struct Area
{
    bool overlaps(const Area& other) const
    {
        return left < other.right - tolerance && other.left < right - tolerance
               && back < other.front - tolerance && other.back < front - tolerance;
    }

    bool isWithin(const Area& other) const
    {
        return left > other.left - tolerance && right < other.right + tolerance
               && back > other.back - tolerance && front < other.front + tolerance;
    }

    bool operator==(const Area&) const = default;

    float left = 0.f;
    float right = 0.f;
    float back = 0.f;
    float front = 0.f;
};

World::Ring outlineAround(const Area& area)
{
    return {{area.left, area.back},
            {area.left, area.front},
            {area.right, area.front},
            {area.right, area.back}};
}

Prism roofWith(const World::Ring& outline)
{
    auto prism = Prism {};
    prism.outline = outline;
    return prism;
}

// Only for frames that line up with the axes of the world.
std::optional<Area> placeIn(RoofFrame& frame, RoofItem item)
{
    auto spot = frame.place(item, itemSize, itemSize);

    if (!spot)
        return {};

    auto half = itemSize * 0.5 + RoofFrame::margin;
    auto [x, z] = spot->centre;
    auto a = frame.toWorld({x - half, z - half});
    auto b = frame.toWorld({x + half, z + half});

    return Area {std::min(a.x, b.x),
                 std::max(a.x, b.x),
                 std::min(a.z, b.z),
                 std::max(a.z, b.z)};
}

constexpr auto wholeRoof = Area {100.f, 124.f, -20.f, 0.f};
constexpr auto notch = Area {110.f, 124.f, -12.f, 0.f};
constexpr auto courtyard = Area {107.f, 117.f, -14.f, -6.f};

World::Ring concaveOutline()
{
    return {{wholeRoof.left, wholeRoof.back},
            {wholeRoof.left, wholeRoof.front},
            {notch.left, notch.front},
            {notch.left, notch.back},
            {notch.right, notch.back},
            {wholeRoof.right, wholeRoof.back}};
}

auto tConcave = test("RoofFrame/itemsStayInsideAConcaveOutline") = []
{
    auto numPlaced = 0;

    for (auto seed = 0u; seed < numSeeds; ++seed)
    {
        auto frame = RoofFrame::of(roofWith(concaveOutline()), seed);

        if (auto placed = placeIn(*frame, RoofItem::firstTank))
        {
            ++numPlaced;
            check(placed->isWithin(wholeRoof));
            check(!placed->overlaps(notch));
        }
    }

    check(numPlaced == numSeeds);
};

auto tCourtyard = test("RoofFrame/itemsStayOutOfCourtyards") = []
{
    auto roof = roofWith(outlineAround(wholeRoof));
    roof.holes.add(outlineAround(courtyard));
    auto numPlaced = 0;

    for (auto seed = 0u; seed < numSeeds; ++seed)
    {
        auto frame = RoofFrame::of(roof, seed);

        if (auto placed = placeIn(*frame, RoofItem::firstTank))
        {
            ++numPlaced;
            check(placed->isWithin(wholeRoof));
            check(!placed->overlaps(courtyard));
        }
    }

    check(numPlaced > numSeeds * 9 / 10);
};

auto tOverlaps = test("RoofFrame/itemsKeepOffEachOtherAndWhatIsBlocked") = []
{
    constexpr auto tallerPart = Area {100.f, 112.f, -20.f, -8.f};
    auto numPairs = 0;

    for (auto seed = 0u; seed < numSeeds; ++seed)
    {
        auto frame = RoofFrame::of(roofWith(outlineAround(wholeRoof)), seed);
        frame->block(outlineAround(tallerPart));

        auto first = placeIn(*frame, RoofItem::firstTank);
        auto second = placeIn(*frame, RoofItem::secondTank);

        check(!first || !first->overlaps(tallerPart));
        check(!second || !second->overlaps(tallerPart));

        if (first && second)
        {
            ++numPairs;
            check(!first->overlaps(*second));
        }
    }

    check(numPairs > numSeeds * 9 / 10);
};

auto tRepeat = test("RoofFrame/theSameSeedGivesTheSamePlace") = []
{
    auto places = eacp::Vector<Area> {};

    for (auto seed = 0u; seed < 20u; ++seed)
    {
        auto place = [&]
        {
            auto frame = RoofFrame::of(roofWith(concaveOutline()), seed);
            return *placeIn(*frame, RoofItem::firstTank);
        };

        auto first = place();
        check(first == place());
        check(!places.contains(first));
        places.add(first);
    }

    check(Shapes::roofSeedOf(1000001) == Shapes::roofSeedOf(1000001));
    check(Shapes::roofSeedOf(1000001) != Shapes::roofSeedOf(1000002));
};

auto tAxis = test("RoofFrame/theFrameFollowsTheLongestEdge") = []
{
    auto turned = World::Ring {{0.f, 0.f}, {-6.f, 8.f}, {18.f, 26.f}, {24.f, 18.f}};
    auto frame = RoofFrame::of(roofWith(turned), 1);

    check(std::abs(frame->area() - 300.0) < tolerance);

    auto origin = frame->toWorld({0.0, 0.0});
    auto along = frame->toWorld({10.0, 0.0});
    check(std::abs(along.x - origin.x - 8.f) < tolerance);
    check(std::abs(along.z - origin.z - 6.f) < tolerance);
};

auto tSmall = test("RoofFrame/smallRoofsHaveNoFrame") = []
{
    auto hasFrame = [](float width, float depth)
    {
        auto outline = outlineAround({0.f, width, 0.f, depth});
        return RoofFrame::of(roofWith(outline), 1).has_value();
    };

    check(!hasFrame(4.f, 4.4f));
    check(hasFrame(4.f, 4.6f));
    check(!hasFrame(2.3f, 30.f));
    check(hasFrame(2.4f, 30.f));
};

auto tNoRoom = test("RoofFrame/itemsThatDoNotFitHaveNoPlace") = []
{
    auto frame = RoofFrame::of(roofWith(outlineAround({0.f, 3.7f, 0.f, 10.f})), 1);
    check(!placeIn(*frame, RoofItem::firstTank));
};
} // namespace RoofFrameTests
