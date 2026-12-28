#include <blendiny/Landmarks/LibertyFigure.h>
#include <blendiny/Landmarks/SolidShapes.h>

#include <EACPModels/Maths/Bounds.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <utility>

namespace LibertyTests
{
using namespace nano;
using namespace blendiny;
using eacp::Maths::Vec3;
using Landmarks::LibertyFigure::foot;
using Shapes::RoofDetailMesh;

struct FigurePart
{
    explicit FigurePart(const Landmarks::Solid& solid)
    {
        Landmarks::addSolids(mesh, {solid}, {}, 0.f);

        for (auto& vertex: mesh.vertices)
            bounds.include(vertex.position);
    }

    std::array<Vec3, 3> triangle(int first) const
    {
        auto corner = [&](int index)
        { return mesh.vertices[(int) mesh.indices[first + index]].position; };

        return {corner(0), corner(1), corner(2)};
    }

    bool isClosed() const
    {
        using Position = std::array<float, 3>;
        auto edges = std::map<std::pair<Position, Position>, int> {};

        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto corners = triangle(first);

            for (auto index = std::size_t {}; index < 3; ++index)
            {
                auto& a = corners[index];
                auto& b = corners[(index + 1) % 3];
                ++edges[{{a.x, a.y, a.z}, {b.x, b.y, b.z}}];
                --edges[{{b.x, b.y, b.z}, {a.x, a.y, a.z}}];
            }
        }

        return !edges.empty()
               && std::ranges::all_of(edges,
                                      [](auto& edge) { return edge.second == 0; });
    }

    // How often the surface goes around the point, counted outwards.
    double turnsAround(const Vec3& point) const
    {
        auto halfAngles = 0.0;

        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto [a, b, c] = triangle(first);
            a = a - point;
            b = b - point;
            c = c - point;

            auto toA = eacp::Maths::length(a);
            auto toB = eacp::Maths::length(b);
            auto toC = eacp::Maths::length(c);

            halfAngles += std::atan2(dot(a, cross(b, c)),
                                     toA * toB * toC + dot(a, b) * toC
                                         + dot(b, c) * toA + dot(c, a) * toB);
        }

        return halfAngles / eacp::Maths::radians(360.f);
    }

    RoofDetailMesh mesh;
    EACPModels::Bounds bounds;
};

eacp::Vector<FigurePart> figure()
{
    auto landmark = Landmarks::Landmark {};
    Landmarks::addLibertyFigure(landmark);
    auto parts = eacp::Vector<FigurePart> {};

    for (auto& solid: landmark.solids)
        parts.add(FigurePart {solid});

    return parts;
}

auto tFigureClosed =
    test("Liberty/everyPartOfTheFigureIsClosedAndFacesOutwards") = []
{
    for (auto& part: figure())
    {
        check(part.isClosed());

        auto numAgainst = 0;

        for (auto first = 0; first < part.mesh.indices.size(); first += 3)
        {
            auto [a, b, c] = part.triangle(first);
            auto facing = cross(b - a, c - a);

            for (auto corner = 0; corner < 3; ++corner)
                numAgainst +=
                    dot(part.mesh.vertices[(int) part.mesh.indices[first + corner]]
                            .normal,
                        facing)
                    < 0.f;
        }

        // The pleats are sharper than their few corners.
        check(numAgainst * 20 < part.mesh.indices.size());

        auto middle = part.bounds.centre();
        auto volume = 0.0;

        for (auto first = 0; first < part.mesh.indices.size(); first += 3)
        {
            auto [a, b, c] = part.triangle(first);
            volume += dot(a - middle, cross(b - middle, c - middle)) / 6.0;
        }

        check(volume > 0.0);
    }
};

auto tFigureHeights = test("Liberty/theFigureReachesFromThePedestalToTheFlame") = []
{
    constexpr auto flameTip = 92.99f;
    auto bounds = EACPModels::Bounds {};

    for (auto& part: figure())
    {
        bounds.include(part.bounds.minimum);
        bounds.include(part.bounds.maximum);
    }

    check(std::abs(bounds.minimum.y - foot) < 0.1f);
    check(std::abs(bounds.maximum.y - flameTip) < 0.01f);
    check(bounds.minimum.x < -9.f);
    check(bounds.minimum.x > -10.f);
    check(bounds.maximum.x > 7.f);
    check(bounds.maximum.x < 9.f);
    check(bounds.maximum.z - bounds.minimum.z > 9.f);
    check(bounds.maximum.z - bounds.minimum.z < 13.f);
};

int numTrianglesOf(const eacp::Vector<FigurePart>& parts)
{
    auto num = 0;

    for (auto& part: parts)
        num += part.mesh.indices.size() / 3;

    return num;
}

auto tFigureSize = test("Liberty/theFigureHasFewEnoughTriangles") = []
{
    auto num = numTrianglesOf(figure());
    check(num > 20'000);
    check(num < 40'000);
};

bool isInside(const eacp::Vector<FigurePart>& parts, const Vec3& point)
{
    return std::ranges::any_of(
        parts, [&](auto& part) { return part.turnsAround(point) > 0.5; });
}

auto tFigureInside = test("Liberty/theBodyIsSolidFromTheFeetToTheSkull") = []
{
    using namespace Landmarks::LibertyFigure;
    auto parts = figure();

    for (auto height = 1.f; height < 33.6f; height += 0.5f)
        check(isInside(parts, {-0.6f, foot + height, -0.1f}));

    for (auto& shoulder: {torchShoulder, tabletShoulder})
        check(isInside(parts, {shoulder[0], foot + shoulder[1], shoulder[2]}));

    check(!isInside(parts, {-0.6f, foot + 34.5f, -0.1f}));
    check(!isInside(parts, {7.5f, foot + 12.f, 0.f}));
};

auto tArms = test("Liberty/theArmsReachFromTheShouldersToTheTorchAndTheTablet") = []
{
    auto parts = figure();
    auto numGaps = 0;

    auto checkAlong = [&](const eacp::Vector<Vec3>& path)
    {
        constexpr auto steps = 20;

        for (auto index = 1; index < path.size(); ++index)
            for (auto step = 0; step <= steps; ++step)
            {
                auto from = path[index - 1];
                auto point = from + (path[index] - from) * ((float) step / steps);
                point.y += foot;
                numGaps += !isInside(parts, point);
            }
    };

    checkAlong({{-3.5f, 25.84f, 0.33f},
                {-5.14f, 30.34f, 1.64f},
                {-6.17f, 33.04f, 2.64f},
                {-6.98f, 37.83f, 4.16f},
                {-7.13f, 39.42f, 4.55f},
                {-7.74f, 40.f, 4.87f},
                {-7.74f, 44.f, 4.87f}});

    checkAlong({{2.02f, 26.22f, -0.36f},
                {3.38f, 24.92f, -0.67f},
                {4.96f, 22.54f, -1.47f},
                {6.03f, 20.17f, -1.79f}});

    check(numGaps == 0);
    check(isInside(parts, {5.05f, foot + 21.29f, 2.87f}));
};

auto tRays = test("Liberty/theCrownHasSevenRays") = []
{
    auto parts = figure();
    auto place = Landmarks::LibertyFigure::head;
    auto landmark = Landmarks::Landmark {};
    auto sculptor = Landmarks::LibertySculpt::Sculptor {landmark.solids, place};
    auto numRays = 0;
    auto wasInside = false;

    for (auto turn = -2.f; turn < 2.f; turn += 0.01f)
    {
        constexpr auto radius = 3.4f;
        auto up = radius * std::cos(turn);

        // The rays lean forwards, those in the middle the most.
        auto index = turn / 0.504f;
        auto forwards = -0.22f + 0.176f + 1.744f * std::cos(turn)
                        + (radius - 1.85f) * (0.41f - 0.041f * index * index);
        auto rootUp = 0.785f + 0.106f * std::cos(turn);
        auto isIn =
            isInside(parts,
                     sculptor.placed({radius * std::sin(turn),
                                      32.21f + rootUp + up - 1.85f * std::cos(turn),
                                      forwards}));

        numRays += isIn && !wasInside;
        wasInside = isIn;
    }

    check(numRays == 7);
};

// Its places are in the head's own space.
struct HeadParts
{
    HeadParts()
    {
        Landmarks::addLibertyHead(landmark);

        for (auto& solid: landmark.solids)
            parts.add(FigurePart {solid});
    }

    bool contains(const Vec3& place) const
    {
        return isInside(parts, sculptor.placed(place));
    }

    // How far the face reaches at a height, straight ahead from there.
    float reachAt(float x, float y) const
    {
        constexpr auto step = 0.01f;
        auto z = 3.f;

        while (z > 0.f && !contains({x, y, z}))
            z -= step;

        return z;
    }

    Landmarks::Landmark landmark {};
    Landmarks::LibertySculpt::Sculptor sculptor {landmark.solids,
                                                 Landmarks::LibertyFigure::head};
    eacp::Vector<FigurePart> parts {};
};

auto tNeckInHead = test("Liberty/theNeckEndsInsideTheHead") = []
{
    constexpr auto neckEnd = Vec3 {-0.69f, foot + 29.9f, -0.39f};
    constexpr auto width = 1.32f;
    constexpr auto depth = 1.19f;
    constexpr auto numPlaces = 24;

    auto head = HeadParts {};

    for (auto index = 0; index < numPlaces; ++index)
    {
        auto turn = Landmarks::LibertySculpt::fullTurn * (float) index / numPlaces;
        auto edge = Vec3 {width * std::sin(turn), 0.f, depth * std::cos(turn)};
        check(isInside(head.parts, neckEnd + edge));
    }
};

auto tFaceFeatures = test("Liberty/theFaceHasANoseLipsAChinAndSunkenEyes") = []
{
    auto head = HeadParts {};
    auto nose = head.reachAt(0.f, 29.75f);
    auto forehead = head.reachAt(0.f, 31.3f);
    auto lips = head.reachAt(0.f, 29.29f);
    auto underLips = head.reachAt(0.f, 29.1f);
    auto chin = head.reachAt(0.f, 28.87f);

    check(nose > forehead + 0.2f);
    check(nose > lips + 0.1f);
    check(lips > underLips + 0.05f);
    check(chin > 1.6f);

    for (auto side: {-1.f, 1.f})
    {
        auto brow = head.reachAt(side * 0.65f, 31.f);
        auto innerCorner = head.reachAt(side * 0.32f, 30.55f);

        check(brow > innerCorner);
        check(nose > head.reachAt(side * 0.6f, 29.75f) + 0.3f);
    }
};

auto tHair = test("Liberty/theHairLiesOverTheSkullAndEndsInABunAndLocks") = []
{
    auto head = HeadParts {};

    check(head.contains({0.f, 30.38f, -3.f}));
    check(!head.contains({0.f, 30.38f, -3.3f}));

    for (auto side: {-1.f, 1.f})
    {
        check(head.contains({side * 1.9f, 31.f, -0.08f}));
        check(head.contains({side * 1.82f, 28.36f, -1.33f}));
        check(head.contains({side * 1.63f, 30.065f, -0.133f}));
    }
};

struct Sight
{
    bool passes(const EACPModels::Bounds& bounds) const
    {
        auto reach = eacp::Maths::length(bounds.maximum - bounds.minimum) * 0.51f;
        return eacp::Maths::length(cross(bounds.centre() - eye, direction)) > reach;
    }

    void lookAt(const FigurePart& part)
    {
        if (passes(part.bounds))
            return;

        for (auto first = 0; first < part.mesh.indices.size(); first += 3)
            lookAt(part.triangle(first));
    }

    void lookAt(const std::array<Vec3, 3>& triangle)
    {
        auto& [a, b, c] = triangle;
        auto ab = b - a;
        auto ac = c - a;
        auto across = cross(direction, ac);
        auto facing = dot(ab, across);

        if (std::abs(facing) < 1e-9f)
            return;

        auto toEye = eye - a;
        auto u = dot(toEye, across) / facing;
        auto upwards = cross(toEye, ab);
        auto v = dot(direction, upwards) / facing;
        auto distance = dot(ac, upwards) / facing;

        if (u >= 0.f && v >= 0.f && u + v <= 1.f && distance > 0.f
            && distance < nearest)
        {
            nearest = distance;
            seesOutside = facing > 0.f;
        }
    }

    bool hasHit() const { return nearest < 1000.f; }

    Vec3 eye;
    Vec3 direction;
    float nearest = 1000.f;
    bool seesOutside = false;
};

auto tFigureSights = test("Liberty/noInsideOfTheFigureIsSeenFromAnySide") = []
{
    constexpr auto numTurns = 12;
    constexpr auto numAcross = 21;
    constexpr auto numUp = 47;
    constexpr auto width = 21.f;
    constexpr auto height = 47.f;
    constexpr auto distance = 60.f;

    auto parts = figure();
    auto numHits = 0;
    auto numInsides = 0;

    for (auto pitch: {-0.5f, 0.f, 0.6f})
        for (auto turnIndex = 0; turnIndex < numTurns; ++turnIndex)
        {
            auto turn =
                Landmarks::LibertySculpt::fullTurn * (float) turnIndex / numTurns;
            auto right = Vec3 {std::cos(turn), 0.f, -std::sin(turn)};
            auto towardsEye = Vec3 {std::sin(turn) * std::cos(pitch),
                                    std::sin(pitch),
                                    std::cos(turn) * std::cos(pitch)};

            for (auto across = 0; across < numAcross; ++across)
                for (auto up = 0; up < numUp; ++up)
                {
                    auto place =
                        right * (((float) across / (numAcross - 1) - 0.5f) * width);
                    place.y = foot + height * ((float) up + 0.5f) / numUp;

                    auto sight = Sight {place + towardsEye * distance, -towardsEye};

                    for (auto& part: parts)
                        sight.lookAt(part);

                    numHits += sight.hasHit();
                    numInsides += sight.hasHit() && !sight.seesOutside;
                }
        }

    constexpr auto numPitches = 3;
    constexpr auto leastShareSeen = 0.25f;
    check((float) numHits
          > leastShareSeen * numPitches * numTurns * numAcross * numUp);
    check(numInsides == 0);
};
} // namespace LibertyTests
