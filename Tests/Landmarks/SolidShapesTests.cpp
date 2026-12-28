#include <blendiny/Landmarks/LandmarkEntries.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Landmarks/LibertyFigure.h>
#include <blendiny/Landmarks/OneWorldTradeMast.h>
#include <blendiny/Landmarks/RoofsAndPanels.h>
#include <blendiny/Landmarks/SolidShapes.h>

#include <EACPModels/Maths/Bounds.h>

#include <eacp/Core/Maths/Constants.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <utility>

namespace SolidShapesTests
{
using namespace nano;
using namespace blendiny;
using Landmarks::Frustum;
using Landmarks::Landmark;
using Landmarks::Lathe;
using Landmarks::Slab;
using Landmarks::Solid;
using Shapes::RoofDetailMesh;
using Shapes::Vec3;

constexpr auto empireState = 1015862;
constexpr auto deck = 320.04f;
constexpr auto tip = 443.18f;
constexpr auto tipAboveTheSea = 458.4f;

const World::Terrain& terrain()
{
    static const auto shared = World::Terrain::embedded();
    return shared;
}

const Landmark& empire()
{
    return *Landmarks::findLandmark(empireState);
}

float baseOf(const Landmark& landmark)
{
    return terrain().heightAt(landmark.frame.centre);
}

struct Part
{
    bool contains(const Vec3& point) const
    {
        for (auto axis = 0; axis < 3; ++axis)
            if (point[axis] < bounds.minimum[axis] - allowed
                || point[axis] > bounds.maximum[axis] + allowed)
                return false;

        return isBehindEveryFace(point) || isSurrounding(point);
    }

    // Also true just outside a convex part.
    bool isBehindEveryFace(const Vec3& point) const
    {
        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto [a, b, c] = triangle(first);
            auto normal = eacp::Maths::normalize(cross(b - a, c - a));

            if (dot(normal, point - a) > allowed)
                return false;
        }

        return true;
    }

    // Adds up the solid angles of the faces, seen from the point.
    bool isSurrounding(const Vec3& point) const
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

        return halfAngles > eacp::Maths::radians(180.f);
    }

    std::array<Vec3, 3> triangle(int first) const
    {
        auto corner = [&](int index)
        { return mesh.vertices[(int) mesh.indices[first + index]].position; };

        return {corner(0), corner(1), corner(2)};
    }

    bool touches(const Part& other) const
    {
        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto [a, b, c] = triangle(first);

            for (auto& point: {a, b, c, (a + b) * 0.5f, (b + c) * 0.5f})
                if (other.contains(point))
                    return true;
        }

        return false;
    }

    static constexpr auto allowed = 0.002f;

    RoofDetailMesh mesh;
    EACPModels::Bounds bounds;
};

Part partOf(Landmark landmark, Solid solid)
{
    landmark.solids = {std::move(solid)};
    auto part = Part {};
    Landmarks::addSolids(part.mesh, landmark, terrain());

    for (auto& vertex: part.mesh.vertices)
        part.bounds.include(vertex.position);

    return part;
}

eacp::Vector<Part> partsOf(const Landmark& landmark)
{
    auto parts = eacp::Vector<Part> {};

    for (auto solid: landmark.solids)
    {
        auto copies = std::exchange(solid.copies, 1);
        auto step = eacp::Maths::radians(360.f / (float) copies);

        for (auto copy = 0; copy < copies; ++copy, solid.firstTurn += step)
            parts.add(partOf(landmark, solid));
    }

    return parts;
}

bool isClosed(const RoofDetailMesh& mesh)
{
    using Position = std::array<float, 3>;
    auto edges = std::map<std::pair<Position, Position>, int> {};

    auto positionAt = [&](int index)
    {
        auto& position = mesh.vertices[(int) mesh.indices[index]].position;
        return Position {position.x, position.y, position.z};
    };

    for (auto index = 0; index < mesh.indices.size(); ++index)
    {
        auto next = index % 3 == 2 ? index - 2 : index + 1;
        auto from = positionAt(index);
        auto to = positionAt(next);
        ++edges[{from, to}];
        --edges[{to, from}];
    }

    return !edges.empty()
           && std::ranges::all_of(edges,
                                  [](auto& edge) { return edge.second == 0; });
}

double volumeOf(const Part& part)
{
    auto middle = part.bounds.centre();
    auto volume = 0.0;

    for (auto first = 0; first < part.mesh.indices.size(); first += 3)
    {
        auto [a, b, c] = part.triangle(first);
        volume += dot(a - middle, cross(b - middle, c - middle)) / 6.0;
    }

    return volume;
}

void checkNormals(const Part& part, float leastLikeness = 0.9f)
{
    auto numWrong = 0;

    for (auto first = 0; first < part.mesh.indices.size(); first += 3)
    {
        auto [a, b, c] = part.triangle(first);
        auto facing = eacp::Maths::normalize(cross(b - a, c - a));

        for (auto corner = 0; corner < 3; ++corner)
        {
            auto& normal =
                part.mesh.vertices[(int) part.mesh.indices[first + corner]].normal;
            numWrong += dot(normal, facing) < leastLikeness;
            numWrong += std::abs(eacp::Maths::length(normal) - 1.f) > 0.001f;
        }
    }

    check(numWrong == 0);
}

auto tLathe = test("SolidShapes/aLatheIsAsWideAsItsProfile") = []
{
    auto landmark =
        Landmark {.frame = {{40.f, -70.f}, 0.4f}, .solidsAxis = {3.f, 2.f}};
    auto cone = Lathe {{{1.f, 2.f}, {4.f, 1.f}}, 32};
    auto part = partOf(landmark, {cone});
    auto axis = landmark.frame.toWorld(landmark.solidsAxis);

    check(isClosed(part.mesh));
    checkNormals(part);
    check(std::abs(volumeOf(part) - 7.0 * 3.14159) < 0.2);
    check(std::abs(part.bounds.minimum.y - baseOf(landmark) - 1.f) < 0.001f);
    check(std::abs(part.bounds.maximum.y - baseOf(landmark) - 4.f) < 0.001f);

    for (auto& vertex: part.mesh.vertices)
    {
        auto& position = vertex.position;
        auto distance = std::hypot(position.x - axis.x, position.z - axis.z);
        auto isLow = position.y < baseOf(landmark) + 2.f;
        check(distance < 0.001f
              || std::abs(distance - (isLow ? 2.f : 1.f)) < 0.001f);
    }
};

auto tSlab = test("SolidShapes/copiesOfASlabFaceAwayFromTheAxis") = []
{
    auto landmark = Landmark {};
    auto plate = Slab {{{-1.f, 0.f}, {1.f, 0.f}, {1.f, 3.f}, {-1.f, 3.f}}, 5.f, 6.f};
    auto mesh = RoofDetailMesh {};
    landmark.solids = {{plate, {}, 4}};
    Landmarks::addSolids(mesh, landmark, terrain());

    auto bounds = EACPModels::Bounds {};

    for (auto& vertex: mesh.vertices)
        bounds.include(vertex.position);

    check(std::abs(bounds.minimum.x + 6.f) < 0.001f);
    check(std::abs(bounds.maximum.x - 6.f) < 0.001f);
    check(std::abs(bounds.minimum.z + 6.f) < 0.001f);
    check(std::abs(bounds.maximum.z - 6.f) < 0.001f);

    auto part = partOf(landmark, {plate});
    check(isClosed(part.mesh));
    checkNormals(part);
    check(std::abs(volumeOf(part) - 6.0) < 0.01);
    check(std::abs(part.bounds.minimum.z - 5.f) < 0.001f);
};

auto tBox = test("SolidShapes/aBoxStandsAboveTheSeaWhereItsFrameIs") = []
{
    auto box = Landmarks::box({3.f, 10.f, -5.f}, {2.f, 6.f, 8.f});
    auto part = Part {};
    Landmarks::addSolids(part.mesh, {{box, {80, 80, 80}}}, {{1000.f, -200.f}, 0.f});

    for (auto& vertex: part.mesh.vertices)
        part.bounds.include(vertex.position);

    auto isAt = [](const Vec3& point, const Vec3& expected)
    { return eacp::Maths::length(point - expected) < 0.001f; };

    check(isClosed(part.mesh));
    checkNormals(part);
    check(std::abs(volumeOf(part) - 2.0 * 6.0 * 8.0) < 0.01);
    check(isAt(part.bounds.minimum, {1002.f, 7.f, -209.f}));
    check(isAt(part.bounds.maximum, {1004.f, 13.f, -201.f}));
};

auto tBeam = test("SolidShapes/aBeamRunsFromEndToEnd") = []
{
    auto landmark = Landmark {.frame = {{40.f, -70.f}, 0.4f}};
    auto start = Vec3 {3.f, 1.f, 3.f};

    for (auto& end: {Vec3 {4.f, 9.f, 0.f},
                     Vec3 {3.f, 7.f, 3.f},
                     Vec3 {3.f, 1.f, 8.f},
                     Vec3 {-6.f, 3.f, 2.f}})
    {
        auto part = partOf(landmark, {Landmarks::Beam {start, end, 0.5f}});
        auto length = eacp::Maths::length(end - start);
        auto middle = (start + end) * 0.5f;
        auto [x, z] = landmark.frame.toWorld({middle.x, middle.z});
        auto drawn = part.bounds.centre();

        check(isClosed(part.mesh));
        checkNormals(part);
        check(std::abs(volumeOf(part) - 0.25 * length) < 0.01);
        check(std::hypot(drawn.x - x, drawn.z - z) < 0.001f);
        check(std::abs(drawn.y - baseOf(landmark) - middle.y) < 0.001f);
    }
};

auto tCrossVault = test("SolidShapes/aCrossVaultIsClosedAlongItsDiagonals") = []
{
    constexpr auto foot = 1.f;
    auto vault = Landmarks::CrossVault {{4.f, 9.f, 5.f}, foot, 48};
    auto landmark = Landmark {.frame = {{40.f, -70.f}, 0.4f}};
    auto part = partOf(landmark, {vault});

    check(isClosed(part.mesh));
    checkNormals(part);
    check(std::abs(part.bounds.minimum.y - baseOf(landmark) - foot) < 0.001f);
    check(std::abs(part.bounds.maximum.y - baseOf(landmark) - 9.f) < 0.001f);

    // Over the plan its height follows the distance from the nearer axis.
    constexpr auto numSlices = 1000;
    constexpr auto slice = 4.0 / numSlices;
    auto volume = 0.0;

    for (auto index = 0; index < numSlices; ++index)
    {
        auto distance = ((double) index + 0.5) * slice;
        auto height = (double) vault.arch.heightAt((float) distance) - foot;
        volume += 8.0 * height * (4.0 - distance) * slice;
    }

    check(std::abs(volumeOf(part) / volume - 1.0) < 0.002);

    vault.steps = 12;
    auto plain = partOf({}, {vault});
    check(isClosed(plain.mesh));
    checkNormals(plain);
    check(std::abs(plain.bounds.maximum.x - 4.f) < 0.001f);
    check(std::abs(plain.bounds.minimum.z + 4.f) < 0.001f);
};

auto tTaperedSweep = test("SolidShapes/aSweepCanWidenAlongItsPath") = []
{
    constexpr auto up = Vec3 {0.f, 1.f, 0.f};
    constexpr auto south = Vec3 {0.f, 0.f, 1.f};

    auto sweep = Landmarks::Sweep {
        {{-0.5f, 0.f}, {-0.5f, 1.f}, {0.5f, 1.f}, {0.5f, 0.f}},
        {{{0.f, 0.f, 4.f}, up, south}, {{12.f, 0.f, 4.f}, up, south, 2.f}}};
    auto part = partOf({}, {sweep});

    check(isClosed(part.mesh));
    checkNormals(part);
    check(std::abs(volumeOf(part) - 28.0) < 0.05);
    check(std::abs(part.bounds.maximum.z - 6.f) < 0.001f);
};

const auto loftLandmark =
    Landmark {.frame = {{40.f, -70.f}, 0.4f}, .solidsAxis = {3.f, 2.f}};

// Starts at the front and goes round to the right.
void addLevelRing(Landmarks::Loft& loft, float height, float radius)
{
    for (auto side = 0; side < loft.pointsPerRow; ++side)
    {
        auto turn = eacp::Maths::radians(360.f * side / loft.pointsPerRow);
        loft.points.add(
            {{radius * std::sin(turn), height, radius * std::cos(turn)}});
    }
}

// Of the loft landmark's axis, at a height.
Vec3 loftAxisAt(float height)
{
    auto [x, z] = loftLandmark.frame.toWorld(loftLandmark.solidsAxis);
    return {x, baseOf(loftLandmark) + height, z};
}

// Whether vertices in one place, except on sharp edges, look the same way.
bool isSmooth(const RoofDetailMesh& mesh)
{
    auto normals = std::map<std::array<float, 3>, Vec3> {};

    return std::ranges::all_of(mesh.vertices,
                               [&](auto& vertex)
                               {
                                   auto [x, y, z] = vertex.position;
                                   auto [known, isNew] =
                                       normals.try_emplace({x, y, z}, vertex.normal);
                                   return isNew || known->second == vertex.normal;
                               });
}

auto tLoftedBall = test("SolidShapes/aLoftedBallIsClosedAndSmoothAllRound") = []
{
    constexpr auto numRows = 24;
    constexpr auto radius = 5.f;
    constexpr auto volume = 4.0 / 3.0 * 3.14159 * 125.0;

    auto ball = Landmarks::Loft {.pointsPerRow = 48, .rowsAreRings = true};

    for (auto row = 0; row <= numRows; ++row)
    {
        auto climb = eacp::Maths::radians(180.f * row / numRows);
        addLevelRing(ball, 9.f - radius * std::cos(climb), radius * std::sin(climb));
    }

    auto part = partOf(loftLandmark, {ball});
    auto middle = loftAxisAt(9.f);

    check(isClosed(part.mesh));
    checkNormals(part);
    check(isSmooth(part.mesh));
    check(std::abs(volumeOf(part) / volume - 1.0) < 0.01);

    for (auto& vertex: part.mesh.vertices)
    {
        auto outwards = (vertex.position - middle) / radius;
        check(std::abs(eacp::Maths::length(outwards) - 1.f) < 0.001f);
        check(dot(vertex.normal, outwards) > 0.9999f);
    }
};

auto tLoftSeam = test("SolidShapes/aLoftIsAsSmoothWhereItsFirstPointIsRepeated") = []
{
    auto tube = Landmarks::Loft {.pointsPerRow = 25, .rowsAreRings = true};

    for (auto height: {1.f, 4.f, 7.f})
        for (auto side = 0; side <= 24; ++side)
        {
            auto turn = eacp::Maths::radians(15.f * side);
            tube.points.add({{2.f * std::sin(turn), height, 2.f * std::cos(turn)}});
        }

    tube.hasCaps = true;
    auto part = partOf(loftLandmark, {tube});

    check(isClosed(part.mesh));
    checkNormals(part);

    for (auto& vertex: part.mesh.vertices)
    {
        auto axis = loftAxisAt(vertex.position.y - baseOf(loftLandmark));
        auto outwards = (vertex.position - axis) / 2.f;
        auto isOnCap = std::abs(vertex.normal.y) > 0.5f;
        check(isOnCap || dot(vertex.normal, outwards) > 0.9999f);
    }
};

auto tLoftedTube = test("SolidShapes/aLoftedTubeHasFlatCaps") = []
{
    auto tube =
        Landmarks::Loft {.pointsPerRow = 48, .rowsAreRings = true, .hasCaps = true};
    addLevelRing(tube, 1.f, 2.f);
    addLevelRing(tube, 4.f, 2.f);
    addLevelRing(tube, 7.f, 2.f);

    auto part = partOf(loftLandmark, {tube});
    auto base = baseOf(loftLandmark);

    check(isClosed(part.mesh));
    checkNormals(part);
    check(std::abs(volumeOf(part) / (3.14159 * 4.0 * 6.0) - 1.0) < 0.01);

    auto numOnCaps = 0;

    for (auto& [position, normal, colour, isMetal]: part.mesh.vertices)
    {
        if (std::abs(normal.y) < 0.001f)
            continue;

        ++numOnCaps;
        check(std::abs(normal.y - (position.y > base + 4.f ? 1.f : -1.f)) < 0.001f);
    }

    check(numOnCaps == 2 * 48 * 3);

    tube.hasCaps = false;
    check(!isClosed(partOf(loftLandmark, {tube}).mesh));
};

auto tLoftEdge = test("SolidShapes/aRowGivenTwiceMakesASharpEdge") = []
{
    auto drum = Landmarks::Loft {.pointsPerRow = 32, .rowsAreRings = true};
    addLevelRing(drum, 1.f, 0.f);

    for (auto height: {1.f, 5.f})
        for (auto time = 0; time < 2; ++time)
            addLevelRing(drum, height, 3.f);

    addLevelRing(drum, 5.f, 0.f);
    auto part = partOf(loftLandmark, {drum});

    check(isClosed(part.mesh));
    checkNormals(part);
    check(std::abs(volumeOf(part) / (3.14159 * 9.0 * 4.0) - 1.0) < 0.01);

    for (auto& vertex: part.mesh.vertices)
    {
        auto upwards = std::abs(vertex.normal.y);
        check(upwards < 0.001f || upwards > 0.999f);
    }
};

auto tLoftedSheet = test("SolidShapes/anOpenLoftIsSeenFromItsOutside") = []
{
    constexpr auto red = Shapes::SrgbColour {255, 0, 0};
    constexpr auto blue = Shapes::SrgbColour {0, 0, 255};

    auto sheet = Landmarks::Loft {.pointsPerRow = 4};

    for (auto height: {2.f, 3.f, 5.f})
        for (auto across: {-3.f, -1.f, 0.f, 3.f})
            sheet.points.add({{across, height, 6.f}});

    sheet.points[0].colour = red;

    auto numFacing = [](const RoofDetailMesh& mesh, float direction)
    {
        auto part = Part {mesh};
        auto count = 0;

        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto [a, b, c] = part.triangle(first);
            count += cross(b - a, c - a).z * direction > 0.f;
        }

        return count;
    };

    auto part = partOf({}, {sheet, blue});
    checkNormals(part);
    check(!isClosed(part.mesh));
    check(part.mesh.indices.size() == 3 * 12);
    check(numFacing(part.mesh, 1.f) == 12);

    for (auto& vertex: part.mesh.vertices)
    {
        auto isFirst =
            vertex.position.x < -2.f && vertex.position.y < baseOf({}) + 2.5f;
        check(vertex.colour == (isFirst ? red : blue));
    }

    sheet.isTwoSided = true;
    auto both = partOf({}, {sheet, blue});
    checkNormals(both);
    check(isClosed(both.mesh));
    check(numFacing(both.mesh, 1.f) == 12);
    check(numFacing(both.mesh, -1.f) == 12);
};

auto tFlatDeck = test("SolidShapes/aDeckReachesFromItsLeftToItsRight") = []
{
    constexpr auto grey = Shapes::SrgbColour {80, 80, 80};
    constexpr auto red = Shapes::SrgbColour {255, 0, 0};
    constexpr auto blue = Shapes::SrgbColour {0, 0, 255};

    auto road = Landmarks::Deck {
        .path = {{{1.f, 9.f, 5.f}, -2.f, 6.f}, {{1.f, 9.f, -7.f}, -2.f, 6.f}},
        .depth = 1.5f,
        .top = red,
        .underside = blue};
    auto part = partOf({}, {road, grey});
    auto base = baseOf({});

    check(isClosed(part.mesh));
    checkNormals(part);
    check(std::abs(volumeOf(part) - 8.0 * 12.0 * 1.5) < 0.01);
    check(std::abs(part.bounds.minimum.x + 1.f) < 0.001f);
    check(std::abs(part.bounds.maximum.x - 7.f) < 0.001f);
    check(std::abs(part.bounds.minimum.y - base - 7.5f) < 0.001f);
    check(std::abs(part.bounds.maximum.y - base - 9.f) < 0.001f);
    check(std::abs(part.bounds.minimum.z + 7.f) < 0.001f);
    check(std::abs(part.bounds.maximum.z - 5.f) < 0.001f);

    for (auto& vertex: part.mesh.vertices)
    {
        check((vertex.colour == red) == (vertex.normal.y > 0.5f));
        check((vertex.colour == blue) == (vertex.normal.y < -0.5f));
    }
};

auto tWideningDeck = test("SolidShapes/aDeckCanWidenWithoutGettingThicker") = []
{
    auto promenade = Landmarks::Deck {.path = {{{0.f, 5.f, 0.f}, -1.74f, 1.74f},
                                               {{0.f, 5.f, -10.f}, -1.74f, 1.74f},
                                               {{0.f, 5.f, -20.f}, -6.55f, 6.55f},
                                               {{0.f, 5.f, -30.f}, -6.55f, 6.55f}},
                                      .depth = 0.34f};
    auto part = partOf({}, {promenade});
    constexpr auto area = 10.0 * (3.48 + (3.48 + 13.1) / 2.0 + 13.1);

    check(isClosed(part.mesh));
    checkNormals(part);
    check(std::abs(volumeOf(part) - area * 0.34) < 0.01);
    check(std::abs(part.bounds.maximum.x - 6.55f) < 0.001f);
    check(std::abs(part.bounds.maximum.y - part.bounds.minimum.y - 0.34f) < 0.001f);
};

// A quarter circle to the right, from the origin. It climbs evenly.
struct Ramp
{
    Landmarks::Deck::Station at(float share) const
    {
        auto heading = eacp::Maths::radians(90.f) * share;
        return {{radius * (1.f - std::cos(heading)),
                 climb * share,
                 -radius * std::sin(heading)},
                left,
                right,
                heading};
    }

    Landmarks::Deck between(int first, int last) const
    {
        auto ramp = Landmarks::Deck {.depth = depth};

        for (auto index = first; index <= last; ++index)
            ramp.path.add(at((float) index / (float) numSteps));

        return ramp;
    }

    static constexpr auto numSteps = 32;
    static constexpr auto radius = 40.f;
    static constexpr auto climb = 6.f;
    static constexpr auto left = -3.f;
    static constexpr auto right = 5.f;
    static constexpr auto depth = 0.8f;
};

auto tRamp = test("SolidShapes/aDeckFollowsACurvedAndSlopingAxis") = []
{
    constexpr auto ramp = Ramp {};
    auto landmark = Landmark {.frame = {{40.f, -70.f}, 0.4f}};
    auto base = baseOf(landmark);
    auto part = partOf(landmark, {ramp.between(0, Ramp::numSteps)});

    // Of the ring between the radii of 35 and 43.
    constexpr auto volume = 3.14159 / 4.0 * (43.0 * 43.0 - 35.0 * 35.0) * 0.8;

    check(isClosed(part.mesh));
    checkNormals(part);
    check(std::abs(volumeOf(part) / volume - 1.0) < 0.002);
    check(std::abs(part.bounds.minimum.y - base + Ramp::depth) < 0.001f);
    check(std::abs(part.bounds.maximum.y - base - Ramp::climb) < 0.001f);

    constexpr auto numSamples = 500;

    for (auto sample = 1; sample < numSamples; ++sample)
    {
        auto [axis, left, right, heading] = ramp.at((float) sample / numSamples);

        auto isInside = [&](float across, float height)
        {
            auto [x, z] =
                landmark.frame.toWorld({axis.x + std::cos(heading) * across,
                                        axis.z + std::sin(heading) * across});
            return part.isSurrounding({x, base + axis.y + height, z});
        };

        for (auto across: {left + 0.1f, 0.f, right - 0.1f})
        {
            check(isInside(across, -0.05f));
            check(isInside(across, 0.05f - Ramp::depth));
            check(!isInside(across, 0.05f));
            check(!isInside(across, -0.05f - Ramp::depth));
        }

        check(!isInside(left - 0.1f, -0.4f));
        check(!isInside(right + 0.1f, -0.4f));
    }
};

auto tJoinedDecks = test("SolidShapes/decksThatShareAStationMeet") = []
{
    constexpr auto ramp = Ramp {};
    constexpr auto joint = 13;
    auto landmark = Landmark {.frame = {{40.f, -70.f}, 0.4f}};
    auto whole = partOf(landmark, {ramp.between(0, Ramp::numSteps)});
    auto first = partOf(landmark, {ramp.between(0, joint)});
    auto second = partOf(landmark, {ramp.between(joint, Ramp::numSteps)});

    using Position = std::array<float, 3>;

    auto positionsOf = [](const Part& part)
    {
        auto positions = std::set<Position> {};

        for (auto& [position, normal, colour, isMetal]: part.mesh.vertices)
            positions.insert({position.x, position.y, position.z});

        return positions;
    };

    auto firstPositions = positionsOf(first);
    auto numShared = 0;

    for (auto& position: positionsOf(second))
        numShared += firstPositions.contains(position);

    check(numShared == 4);
    check(std::abs(volumeOf(first) + volumeOf(second) - volumeOf(whole)) < 0.01);
};

double areaBelow(const eacp::Vector<Slab::Corner>& curve, float foot)
{
    auto area = 0.0;

    for (auto index = 1; index < curve.size(); ++index)
    {
        auto& from = curve[index - 1];
        auto& to = curve[index];
        area +=
            (to.across - from.across) * (from.height + to.height - 2.0 * foot) / 2.0;
    }

    return area;
}

double volumeOf(const Landmarks::Archway& wall)
{
    auto depth = wall.front - wall.back;
    auto outside = (double) (wall.right - wall.left) * (wall.top - wall.foot);
    return (outside - areaBelow(wall.curve, wall.foot)) * depth;
}

void checkArchway(const Landmarks::Archway& wall)
{
    auto part = partOf({}, {wall});
    auto base = baseOf({});

    check(isClosed(part.mesh));
    checkNormals(part);
    check(std::abs(volumeOf(part) / volumeOf(wall) - 1.0) < 0.001);
    check(std::abs(part.bounds.minimum.x - wall.left) < 0.001f);
    check(std::abs(part.bounds.maximum.x - wall.right) < 0.001f);
    check(std::abs(part.bounds.minimum.y - base - wall.foot) < 0.001f);
    check(std::abs(part.bounds.maximum.y - base - wall.top) < 0.001f);
    check(std::abs(part.bounds.minimum.z - wall.back) < 0.001f);
    check(std::abs(part.bounds.maximum.z - wall.front) < 0.001f);

    auto middle = (wall.back + wall.front) * 0.5f;

    for (auto [across, height]: wall.curve)
    {
        check(part.isSurrounding({across, base + height + 0.05f, middle}));

        if (height - 0.05f > wall.foot)
            check(!part.isSurrounding(
                {across * 0.99f, base + height - 0.05f, middle}));
    }
}

auto tRoundArchway = test("SolidShapes/aRoundArchwayIsOpenDownToItsFoot") = []
{
    constexpr auto numSteps = 24;

    for (auto foot: {1.f, 5.f})
    {
        auto arch = Landmarks::Arch {4.f, 9.f, 4.f};
        auto wall = Landmarks::Archway {-6.f, 7.f, foot, 11.f, {}, -1.f, 2.f};

        for (auto step = 0; step <= numSteps; ++step)
            wall.curve.add(
                arch.at(eacp::Maths::radians(180.f * step / numSteps - 90.f)));

        checkArchway(wall);
    }
};

// The turn counts from the left springing, so that rounding leaves the crown a hair
// off the middle.
Landmarks::Archway archwayAround(float halfWidth, float rise, int numSteps)
{
    constexpr auto springing = 9.9822f;

    auto wall = Landmarks::Archway {.left = -halfWidth - 1.3f,
                                    .right = halfWidth + 2.1f,
                                    .foot = -0.6f,
                                    .top = springing + rise + 1.7f,
                                    .back = -2.7178f,
                                    .front = 2.7178f};

    for (auto step = 0; step <= numSteps; ++step)
    {
        auto turn = eacp::Maths::radians(180.f) * (float) step / (float) numSteps;
        wall.curve.add(
            {-halfWidth * std::cos(turn), springing + rise * std::sin(turn)});
    }

    return wall;
}

auto tEveryArchway = test("SolidShapes/anArchwayIsClosedWhateverItsOpening") = []
{
    auto unturned = Landmark {};
    auto turned = Landmark {.frame = {{40.f, -70.f}, 0.4f}};

    for (auto halfWidth: {0.8f, 1.61f, 2.35f, 4.572f, 7.9f})
        for (auto flatness: {0.3f, 1.f, 1.9f})
            for (auto numSteps: {2, 5, 12, 16, 24, 36, 48})
            {
                auto wall = archwayAround(halfWidth, halfWidth * flatness, numSteps);

                for (auto& landmark: {unturned, turned})
                {
                    auto part = partOf(landmark, {wall});
                    check(isClosed(part.mesh));
                    checkNormals(part);
                    check(std::abs(volumeOf(part) / volumeOf(wall) - 1.0) < 0.001);
                }
            }
};

auto tPointedArchway = test("SolidShapes/anArchwayCanBePointed") = []
{
    constexpr auto numSteps = 12;
    constexpr auto halfWidth = 5.15f;
    constexpr auto springing = 61.48f;
    constexpr auto rise = 11.86f;
    constexpr auto radius =
        (halfWidth * halfWidth + rise * rise) / (2.f * halfWidth);

    auto wall = Landmarks::Archway {-6.5f, 7.17f, 37.2f, 79.94f, {}, -4.55f, 4.55f};

    for (auto step = -numSteps; step <= numSteps; ++step)
    {
        auto climbed = rise * (float) (numSteps - std::abs(step)) / numSteps;
        auto inwards = radius - std::sqrt(radius * radius - climbed * climbed);
        auto across = halfWidth - inwards;
        wall.curve.add({step < 0 ? -across : across, springing + climbed});
    }

    checkArchway(wall);
};

auto tChryslerCrown = test("SolidShapes/theChryslersAreClosedAndFaceOutwards") = []
{
    constexpr auto chryslerBin = 1036156;
    auto parts = partsOf(*Landmarks::findLandmark(chryslerBin));
    check(parts.size() > 500);

    for (auto& part: parts)
    {
        check(isClosed(part.mesh));
        check(volumeOf(part) > 0.0);
        checkNormals(part);
    }
};

auto tFrustum = test("SolidShapes/aFrustumJoinsItsTwoRings") = []
{
    auto lower = World::Ring {{-3.f, 2.f}, {3.f, 2.f}, {3.f, -2.f}, {-3.f, -2.f}};
    auto upper = World::Ring {{-1.f, 1.f}, {1.f, 1.f}, {1.f, -1.f}, {-1.f, -1.f}};
    auto landmark = Landmark {};
    auto part = partOf(landmark, {Frustum {5.f, 8.f, lower, upper}});

    check(isClosed(part.mesh));
    checkNormals(part);
    check(std::abs(volumeOf(part) - 38.0) < 0.01);
    check(std::abs(part.bounds.minimum.y - baseOf(landmark) - 5.f) < 0.001f);
    check(std::abs(part.bounds.maximum.y - baseOf(landmark) - 8.f) < 0.001f);
};

// Also at an angle, where rounding differs from corner to corner.
void checkSolid(const Solid& solid, double volume, const EACPModels::Bounds& bounds)
{
    constexpr auto allowed = 0.001f;
    auto part = partOf({}, solid);
    auto turned = partOf({.frame = {{-350.41f, -4503.12f}, -1.50805f}}, solid);

    for (auto* each: {&part, &turned})
    {
        check(isClosed(each->mesh));
        checkNormals(*each);
        check(std::abs(volumeOf(*each) / volume - 1.0) < 0.001);
    }

    auto base = Vec3 {0.f, baseOf({}), 0.f};
    auto low = part.bounds.minimum - base - bounds.minimum;
    auto high = part.bounds.maximum - base - bounds.maximum;

    for (auto axis = 0; axis < 3; ++axis)
    {
        check(std::abs(low[axis]) < allowed);
        check(std::abs(high[axis]) < allowed);
    }
}

double prismoidVolume(const Frustum& frustum)
{
    auto sizeOf = [](const World::Ring& ring)
    { return World::PointXZ {ring[1].x - ring[0].x, ring[0].z - ring[3].z}; };

    auto lower = sizeOf(frustum.lower);
    auto upper = sizeOf(frustum.upper);
    auto middleArea = (lower.x + upper.x) * (lower.z + upper.z);

    return (frustum.top - frustum.bottom) / 6.0
           * (lower.x * lower.z + middleArea + upper.x * upper.z);
}

constexpr auto roofBase = Landmarks::RoofBase {{3.f, 30.f, -5.f}, 12.f, 8.f};
constexpr auto roofBounds =
    EACPModels::Bounds {{-3.f, 30.f, -9.f}, {9.f, 34.f, -1.f}};

bool hasRidge(const Frustum& roof, World::PointXZ from, World::PointXZ to)
{
    return std::ranges::count(roof.upper, from) > 0
           && std::ranges::count(roof.upper, to) > 0
           && std::ranges::all_of(roof.upper,
                                  [&](const World::PointXZ& corner)
                                  { return corner == from || corner == to; });
}

auto tGable = test("SolidShapes/aGableHasARidgeAsLongAsItsBase") = []
{
    using Landmarks::Ridge;
    auto across = Landmarks::gable(roofBase, 4.f, Ridge::across);
    auto outwards = Landmarks::gable(roofBase, 4.f, Ridge::outwards);

    check(hasRidge(across, {-3.f, -5.f}, {9.f, -5.f}));
    check(hasRidge(outwards, {3.f, -9.f}, {3.f, -1.f}));

    for (auto& roof: {across, outwards})
        checkSolid({roof}, 12.0 * 8.0 * 4.0 / 2.0, roofBounds);
};

auto tHip = test("SolidShapes/aHippedRoofSlopesAlikeOnAllSides") = []
{
    auto roof = Landmarks::hip(roofBase, 4.f);
    check(hasRidge(roof, {1.f, -5.f}, {5.f, -5.f}));
    checkSolid({roof}, prismoidVolume(roof), roofBounds);

    auto deep = Landmarks::hip({roofBase.middle, 8.f, 12.f}, 4.f);
    check(hasRidge(deep, {3.f, -7.f}, {3.f, -3.f}));
    checkSolid(
        {deep}, prismoidVolume(deep), {{-1.f, 30.f, -11.f}, {7.f, 34.f, 1.f}});
};

auto tPyramid = test("SolidShapes/aHippedRoofOverASquareIsAPyramid") = []
{
    auto roof = Landmarks::hip({roofBase.middle, 6.f, 6.f}, 4.f);
    check(hasRidge(roof, {3.f, -5.f}, {3.f, -5.f}));
    checkSolid(
        {roof}, 6.0 * 6.0 * 4.0 / 3.0, {{0.f, 30.f, -8.f}, {6.f, 34.f, -2.f}});
};

auto tFlatRoof = test("SolidShapes/aRoofCanHaveALevelTop") = []
{
    auto plain = Landmarks::hip(roofBase, 4.f, {12.f, 8.f});
    checkSolid({plain}, 12.0 * 8.0 * 4.0, roofBounds);

    auto tapered = Landmarks::hip(roofBase, 4.f, {6.f, 2.f});
    checkSolid({tapered}, prismoidVolume(tapered), roofBounds);
};

// Its middle is 10 m to the left, on a wall 20 m from the axis.
constexpr auto windowPanel = Landmarks::Panel {
    .across = -10.f, .foot = 5.f, .width = 4.f, .height = 9.f, .wall = 20.f};
constexpr auto windowBounds =
    EACPModels::Bounds {{-12.f, 5.f, 19.95f}, {-8.f, 14.f, 20.05f}};
constexpr auto windowDepth = 0.1;

auto tArchedPanel = test("SolidShapes/anArchedPanelHasARoundHead") = []
{
    auto panel = windowPanel;
    panel.steps = 96;

    auto half = 2.0;
    auto halfCircle = half * half * eacp::Maths::radians(90.f);
    checkSolid({Landmarks::archedPanel(panel)},
               (4.0 * (9.0 - half) + halfCircle) * windowDepth,
               windowBounds);

    panel.rise = 1.f;
    checkSolid({Landmarks::archedPanel(panel)},
               (4.0 * 8.0 + halfCircle / 2.0) * windowDepth,
               windowBounds);
};

auto tPointedPanel = test("SolidShapes/aPointedPanelComesToAPoint") = []
{
    auto panel = windowPanel;
    panel.steps = 96;

    // Two sixths of a circle as wide as the panel, less the triangle they share.
    auto triangle = 4.0 * 4.0 * std::sqrt(3.0) / 4.0;
    auto sixth = 4.0 * 4.0 * eacp::Maths::radians(30.f);
    auto rise = 2.0 * std::sqrt(3.0);
    auto slab = Landmarks::pointedPanel(panel);
    checkSolid({slab},
               (4.0 * (9.0 - rise) + 2.0 * sixth - triangle) * windowDepth,
               windowBounds);

    check(std::ranges::count(slab.outline, 14.f, &Slab::Corner::height) == 1);
};

auto tPanelHeads = test("SolidShapes/aPanelCanBeAllHead") = []
{
    for (auto makePanel: {Landmarks::archedPanel, Landmarks::pointedPanel})
        for (auto height: {2.f, 3.f})
        {
            auto panel = windowPanel;
            panel.height = height;
            panel.rise = height;

            auto slab = makePanel(panel);
            auto area = -areaBelow(slab.outline, panel.foot);
            auto bounds = windowBounds;
            bounds.maximum.y = 5.f + height;

            check(slab.outline.size() == panel.steps + 1);
            checkSolid({slab}, area * windowDepth, bounds);
        }
};

// An L, 3 wide and 2 high, whose area is 4.
const auto angleSection = eacp::Vector<Landmarks::Sweep::Step> {
    {5.f, 0.f}, {5.f, 1.f}, {6.f, 1.f}, {6.f, 3.f}, {7.f, 3.f}, {7.f, 0.f}};

auto tStraightSweep = test("SolidShapes/aStraightSweepIsClosedAtBothEnds") = []
{
    constexpr auto up = Vec3 {0.f, 1.f, 0.f};
    constexpr auto south = Vec3 {0.f, 0.f, 1.f};
    constexpr auto red = Shapes::SrgbColour {255, 0, 0};
    constexpr auto blue = Shapes::SrgbColour {0, 0, 255};

    auto sweep = Landmarks::Sweep {
        angleSection, {{{-2.f, 0.f, 4.f}, up, south}, {{8.f, 0.f, 4.f}, up, south}}};
    sweep.section[3].colour = red;

    auto part = partOf({}, {sweep, blue});
    check(isClosed(part.mesh));
    checkNormals(part);
    check(std::abs(volumeOf(part) - 40.0) < 0.01);
    check(std::abs(part.bounds.minimum.x + 2.f) < 0.001f);
    check(std::abs(part.bounds.maximum.x - 8.f) < 0.001f);
    check(std::abs(part.bounds.minimum.z - 4.f) < 0.001f);
    check(std::abs(part.bounds.maximum.z - 7.f) < 0.001f);

    auto upperUnderside = baseOf({}) + 5.5f;

    for (auto& [position, normal, colour, isMetal]: part.mesh.vertices)
        check((colour == red) == (normal.y < -0.5f && position.y > upperUnderside));
};

auto tRoundSweep = test("SolidShapes/aSweepRoundACircleIsClosedAndSmooth") = []
{
    constexpr auto numStations = 48;
    constexpr auto radius = 2.f;

    auto landmark = Landmark {.frame = {{40.f, -70.f}, 0.4f}};
    auto sweep = Landmarks::Sweep {angleSection, {}, true};

    for (auto index = 0; index < numStations; ++index)
    {
        auto turn = eacp::Maths::radians(360.f * (float) index / numStations);
        auto outwards = Vec3 {std::sin(turn), 0.f, std::cos(turn)};
        sweep.path.add({outwards * radius, {0.f, 1.f, 0.f}, outwards});
    }

    auto part = partOf(landmark, {sweep});
    check(isClosed(part.mesh));
    checkNormals(part);

    // Of the rings of 1 by 1 and 3 by 1 around the circle.
    constexpr auto volume = 3.14159 * ((9.0 - 4.0) + (25.0 - 4.0));
    check(std::abs(volumeOf(part) / volume - 1.0) < 0.01);

    auto [x, z] = landmark.frame.centre;

    for (auto& [position, normal, colour, isMetal]: part.mesh.vertices)
    {
        auto distance = std::hypot(position.x - x, position.z - z);
        auto isUpright = std::abs(normal.y) < 0.001f;
        auto sideways =
            (normal.x * (position.x - x) + normal.z * (position.z - z)) / distance;
        check(!isUpright || std::abs(std::abs(sideways) - 1.f) < 0.001f);
    }
};

auto tFlatiron = test("SolidShapes/theFlatironsAreClosedAndFaceOutwards") = []
{
    constexpr auto flatironBin = 1016278;
    auto parts = partsOf(*Landmarks::findLandmark(flatironBin));
    check(parts.size() > 13);

    for (auto& part: parts)
    {
        check(isClosed(part.mesh));
        check(volumeOf(part) > 0.0);
        checkNormals(part);
    }
};

auto tCrown = test("SolidShapes/theEmpireStateCrownIsClosedAndFacesOutwards") = []
{
    for (auto& part: partsOf(empire()))
    {
        check(isClosed(part.mesh));
        check(volumeOf(part) > 0.0);
        checkNormals(part);
    }
};

const eacp::Vector<Part>& fortWithTheStatue()
{
    static const auto shared = partsOf(Landmarks::fortWood());
    return shared;
}

// The smooth statue has tests of its own.
const eacp::Vector<Part>& fortAndPedestal()
{
    static const auto shared = []
    {
        auto fort = Landmarks::fortWood();
        auto statue = Landmark {};
        Landmarks::addLibertyFigure(statue);
        fort.solids.resize(fort.solids.size() - statue.solids.size());
        return partsOf(fort);
    }();

    return shared;
}

auto tFortWood = test("SolidShapes/theStarFortIsClosedAndFacesOutwards") = []
{
    auto parts = fortAndPedestal();
    auto gunPort = Landmarks::fortWood();
    gunPort.solids = std::exchange(gunPort.solidGroups, {})[0].solids;
    parts.addFrom(partsOf(gunPort));

    for (auto& part: parts)
    {
        check(isClosed(part.mesh));
        check(volumeOf(part) > 0.0);
        checkNormals(part);
    }
};

auto tLoggia = test("SolidShapes/thePedestalHasALoggiaOnFourSides") = []
{
    constexpr auto columnSpacing = 2.81f;
    constexpr auto columnsOutwards = 8.f;
    constexpr auto wallOutwards = 7.f;
    constexpr auto height = 35.5f;
    auto fort = Landmarks::fortWood();

    for (auto side = 0; side < 4; ++side)
    {
        auto turn = eacp::Maths::radians(90.f * (float) side);

        auto isStone = [&](float across, float outwards)
        {
            auto onAxes = Landmarks::Frame {{}, turn}.toWorld({across, outwards});
            auto [x, z] = fort.frame.toWorld(onAxes);
            auto point = Vec3 {x, baseOf(fort) + height, z};

            return std::ranges::any_of(fortAndPedestal(),
                                       [&](const Part& part)
                                       { return part.contains(point); });
        };

        for (auto column: {-1.5f, -0.5f, 0.5f, 1.5f})
            check(isStone(column * columnSpacing, columnsOutwards));

        for (auto bay: {-1.f, 0.f, 1.f})
        {
            check(!isStone(bay * columnSpacing, columnsOutwards));
            check(isStone(bay * columnSpacing, wallOutwards));
        }
    }
};

Part groupOf(Landmark landmark,
             const Solid& solid,
             const eacp::Vector<Landmarks::Frame>& places)
{
    landmark.solidGroups.add({.places = places, .solids = {solid}});
    auto part = Part {};
    Landmarks::addSolids(part.mesh, landmark, terrain());

    for (auto& vertex: part.mesh.vertices)
        part.bounds.include(vertex.position);

    return part;
}

eacp::Vector<Solid> oneOfEveryShape()
{
    constexpr auto up = Vec3 {0.f, 1.f, 0.f};
    constexpr auto east = Vec3 {1.f, 0.f, 0.f};
    constexpr auto south = Vec3 {0.f, 0.f, 1.f};

    auto arch = Landmarks::Arch {1.3f, 4.1f, 1.3f};
    auto archway = Landmarks::Archway {-2.1f, 2.3f, 0.2f, 5.3f, {}, -0.7f, 0.9f};

    for (auto turn: {-90.f, -45.f, 0.f, 45.f, 90.f})
        archway.curve.add(arch.at(eacp::Maths::radians(turn)));

    return {
        {Lathe {{{0.1f, 1.7f}, {4.3f, 1.1f}, {5.9f, 0.f}}, 24}},
        {Slab {{{-1.1f, 0.3f}, {1.7f, 0.3f}, {0.2f, 3.1f}}, 0.7f, 2.9f}},
        {Landmarks::Beam {{0.3f, 0.1f, 1.9f}, {-1.3f, 4.7f, 0.4f}, 0.3f}},
        {Frustum {0.3f,
                  6.1f,
                  {{-2.3f, 1.9f}, {2.3f, 1.9f}, {2.3f, -1.9f}, {-2.3f, -1.9f}},
                  {{-0.7f, 0.3f}, {0.7f, 0.3f}, {0.7f, -0.3f}, {-0.7f, -0.3f}}}},
        {Landmarks::Sweep {
            {{-0.5f, 0.f}, {-0.5f, 1.1f}, {0.7f, 1.1f}, {0.7f, 0.f}},
            {{{-1.3f, 1.f, 2.1f}, up, south}, {{3.7f, 1.f, 2.1f}, up, south}}}},
        {Landmarks::Sweep {{{-0.5f, 0.f}, {-0.5f, 0.7f}, {0.7f, 0.7f}, {0.7f, 0.f}},
                           {{{0.f, 1.f, 2.1f}, up, south},
                            {{2.1f, 1.f, 0.f}, up, east},
                            {{0.f, 1.f, -2.1f}, up, south * -1.f},
                            {{-2.1f, 1.f, 0.f}, up, east * -1.f}},
                           true}},
        {Landmarks::CrossVault {{2.3f, 5.1f, 2.1f}, 0.9f, 16}},
        {Landmarks::Deck {.path = {{{1.1f, 2.3f, 3.1f}, -1.7f, 1.3f},
                                   {{1.1f, 2.9f, -2.7f}, -1.7f, 1.3f}},
                          .depth = 0.6f}},
        {archway},
        {Landmarks::Screen {
            .middle = {0.7f, 3.f, 2.f}, .width = 4.f, .height = 2.f}},
        {Landmarks::Screen {.middle = {0.7f, 3.f, 2.f},
                            .width = 4.f,
                            .height = 2.f,
                            .bendRadius = 1.9f}},
        {Landmarks::Screen {.middle = {0.f, 3.f, 2.f},
                            .width = eacp::Maths::radians(360.f) * 2.f,
                            .height = 2.f,
                            .bendRadius = 2.f}}};
}

auto tGroupShapes =
    test("SolidShapes/everyShapeIsClosedOnATurnedAndShiftedAxis") = []
{
    constexpr auto allowed = 0.001f;
    auto landmark = Landmark {.frame = {{140.f, -270.f}, 0.4f}};

    for (auto& solid: oneOfEveryShape())
    {
        auto upright = Part {};
        Landmarks::addSolids(upright.mesh, {solid}, Landmarks::Frame {});

        for (auto& vertex: upright.mesh.vertices)
            upright.bounds.include(vertex.position);

        for (auto turn = -3.f; turn < 3.2f; turn += 0.37f)
        {
            auto place = Landmarks::Frame {{17.3f + turn, -31.7f}, turn};
            auto part = groupOf(landmark, solid, {place});
            auto expected = EACPModels::Bounds {};

            for (auto& [position, normal, colour, isMetal]: upright.mesh.vertices)
            {
                auto local = place.toWorld({position.x, position.z});
                auto [x, z] = landmark.frame.toWorld(local);
                expected.include(Vec3 {x, position.y + baseOf(landmark), z});
            }

            check(isClosed(part.mesh));
            check(volumeOf(part) > 0.0);
            check(std::abs(volumeOf(part) - volumeOf(upright)) < 0.02);
            check(eacp::Maths::length(part.bounds.minimum - expected.minimum)
                  < allowed);
            check(eacp::Maths::length(part.bounds.maximum - expected.maximum)
                  < allowed);
        }
    }
};

auto tGroupNormals = test("SolidShapes/aGroupFacesOutwards") = []
{
    auto landmark = Landmark {.frame = {{140.f, -270.f}, 0.4f}};
    auto place = Landmarks::Frame {{17.3f, -31.7f}, 2.1f};

    auto isSmoothedOverCorners = [](const Solid& solid)
    {
        auto* sweep = std::get_if<Landmarks::Sweep>(&solid.shape);
        return sweep != nullptr && sweep->isRing;
    };

    for (auto& solid: oneOfEveryShape())
        if (!isSmoothedOverCorners(solid))
            checkNormals(groupOf(landmark, solid, {place}));
};

auto tGroupPlaces = test("SolidShapes/aGroupStandsAtEveryPlace") = []
{
    auto landmark =
        Landmark {.frame = {{40.f, -70.f}, 0.4f}, .solidsAxis = {3.f, 2.f}};
    auto column = Lathe {{{0.f, 0.8f}, {9.f, 0.6f}}, 32};
    auto places = eacp::Vector<Landmarks::Frame> {
        {{-20.f, 5.f}}, {{0.f, 5.f}, 1.3f}, {{20.f, -5.f}, -0.7f}};
    auto part = groupOf(landmark, {column}, places);
    auto numPerPlace = part.mesh.vertices.size() / places.size();

    check(isClosed(part.mesh));
    check(numPerPlace > 0);

    for (auto index = 0; index < part.mesh.vertices.size(); ++index)
    {
        auto& position = part.mesh.vertices[index].position;
        auto axis = landmark.frame.toWorld(places[index / numPerPlace].centre);
        check(std::hypot(position.x - axis.x, position.z - axis.z) < 0.801f);
    }
};

auto tGroupOnSolidsAxis =
    test("SolidShapes/aGroupOnTheSolidsAxisIsDrawnAsTheSolidsAre") = []
{
    auto landmark =
        Landmark {.frame = {{40.f, -70.f}, 0.4f}, .solidsAxis = {3.f, 2.f}};

    for (auto solid: oneOfEveryShape())
    {
        solid.colour = {80, 90, 100};
        solid.copies = 3;
        solid.firstTurn = 0.2f;
        solid.isMetal = true;

        auto expected = partOf(landmark, solid).mesh;
        auto place = Landmarks::Frame {landmark.solidsAxis};
        auto drawn = groupOf(landmark, solid, {place}).mesh;

        auto isSame = [](auto& a, auto& b)
        {
            return a.position == b.position && a.normal == b.normal
                   && a.colour == b.colour && a.isMetal == b.isMetal;
        };

        check(std::ranges::equal(drawn.vertices, expected.vertices, isSame));
        check(std::ranges::equal(drawn.indices, expected.indices));
    }
};

void checkGroupsOf(int bin)
{
    // Small round statues have few corners.
    constexpr auto likenessOnALoft = 0.3f;

    auto& landmark = *Landmarks::findLandmark(bin);
    auto parts = partsOf(landmark);
    auto lofts = eacp::Vector<Part> {};

    for (auto& group: landmark.solidGroups)
        for (auto& place: group.places)
            for (auto& solid: group.solids)
            {
                auto isLoft = std::holds_alternative<Landmarks::Loft>(solid.shape);
                auto& alike = isLoft ? lofts : parts;
                alike.add(groupOf({.frame = landmark.frame}, solid, {place}));
            }

    check(parts.size() > 500);

    for (auto& part: parts)
        checkNormals(part);

    for (auto& part: lofts)
        checkNormals(part, likenessOnALoft);

    parts.addFrom(lofts);

    for (auto& part: parts)
    {
        check(isClosed(part.mesh));
        check(volumeOf(part) > 0.0);
    }
};

auto tCathedral = test("SolidShapes/StPatricksIsClosedAndFacesOutwards") = []
{ checkGroupsOf(1081150); };

auto tTerminal = test("SolidShapes/grandCentralIsClosedAndFacesOutwards") = []
{ checkGroupsOf(1035381); };

auto tScreen = test("SolidShapes/aScreenShowsItsPictureBeforeItsCase") = []
{
    auto screen =
        Landmarks::Screen {.picture = {.pattern = Shapes::ScreenPattern::ticker},
                           .middle = {1.f, 6.f, 3.f},
                           .width = 8.f,
                           .height = 2.f,
                           .depth = 0.5f};
    auto part = partOf({}, {screen});
    auto base = baseOf({});

    check(part.mesh.screens.size() == 1);
    auto& panel = part.mesh.screens[0];
    check(panel.picture == screen.picture);
    check(panel.width == 8.f && panel.height == 2.f);
    check(panel.foot.size() == 2);
    check(eacp::Maths::length(panel.foot[0] - Vec3 {-3.f, base + 5.f, 3.f})
          < 0.001f);
    check(eacp::Maths::length(panel.foot[1] - Vec3 {5.f, base + 5.f, 3.f}) < 0.001f);

    auto& [lowest, highest] = part.bounds;
    check(highest.z < 3.f && highest.z > 2.95f);
    check(std::abs(lowest.z - 2.5f) < 0.001f);
    check(std::abs(highest.x - 5.f - Landmarks::screenRim) < 0.001f);
    check(std::abs(highest.y - base - 7.f - Landmarks::screenRim) < 0.001f);
};

auto tDrum = test("SolidShapes/aBentScreenLiesOnItsDrum") = []
{
    constexpr auto radius = 8.51f;

    for (auto shareOfTurn: {0.25f, 1.f})
    {
        auto width = eacp::Maths::radians(360.f) * radius * shareOfTurn;
        auto part = partOf({},
                           {Landmarks::Screen {.middle = {0.f, 20.f, radius},
                                               .width = width,
                                               .height = 30.f,
                                               .bendRadius = radius}});
        auto& foot = part.mesh.screens[0].foot;
        auto length = 0.f;

        for (auto index = 0; index < foot.size(); ++index)
        {
            check(std::abs(std::hypot(foot[index].x, foot[index].z) - radius)
                  < 0.001f);

            if (index == 0)
                continue;

            auto middle = (foot[index] + foot[index - 1]) * 0.5f;
            auto isBeforeTheCase = [&](const Shapes::RoofDetailVertex& vertex)
            {
                return std::hypot(vertex.position.x, vertex.position.z)
                       < std::hypot(middle.x, middle.z) - 0.005f;
            };

            check(std::ranges::all_of(part.mesh.vertices, isBeforeTheCase));
            length += eacp::Maths::length(foot[index] - foot[index - 1]);
        }

        check(std::abs(length - width) < 0.01f * width);

        auto isClosedDrum = eacp::Maths::length(foot.back() - foot.front()) < 0.001f;
        check(isClosedDrum == (shareOfTurn == 1.f));
        check(shareOfTurn == 1.f || foot.front().x < foot.back().x);
    }
};

auto tMetal = test("SolidShapes/onlySolidsMarkedAsMetalAreShiny") = []
{
    for (auto isShiny: {false, true})
    {
        auto triangle = Slab {{{0.f, 0.f}, {2.f, 0.f}, {0.f, 2.f}}, 0.f, 1.f};
        auto solid = Solid {triangle};
        solid.isMetal = isShiny;

        for (auto& vertex: partOf({}, solid).mesh.vertices)
            check(vertex.isMetal == isShiny);
    }

    for (auto& part: partsOf(empire()))
        for (auto& vertex: part.mesh.vertices)
            check(!vertex.isMetal);
};

auto tHeights =
    test("SolidShapes/theEmpireStateCrownReachesFromTheRoofToTheTip") = []
{
    auto bounds = EACPModels::Bounds {};

    for (auto& part: partsOf(empire()))
        bounds.include(part.bounds);

    auto base = baseOf(empire());
    check(std::abs(bounds.minimum.y - base - deck) < 0.01f);
    check(std::abs(bounds.maximum.y - base - tip) < 0.01f);
    check(std::abs(bounds.maximum.y - tipAboveTheSea) < 0.1f);
};

struct Support
{
    int numOnTheRoof = 0;
    int numHeld = 0;
};

Support supportOf(const eacp::Vector<Part>& parts, float roof)
{
    auto held = std::set<int> {};
    auto reached = eacp::Vector<int> {};

    auto hold = [&](int index)
    {
        held.insert(index);
        reached.add(index);
    };

    for (auto index = 0; index < parts.size(); ++index)
        if (parts[index].bounds.minimum.y < roof + 0.01f)
            hold(index);

    auto numOnTheRoof = reached.size();

    for (auto next = 0; next < reached.size(); ++next)
        for (auto index = 0; index < parts.size(); ++index)
        {
            auto& holder = parts[reached[next]];

            if (!held.contains(index)
                && (parts[index].touches(holder) || holder.touches(parts[index])))
                hold(index);
        }

    return {numOnTheRoof, reached.size()};
}

auto tJoined = test("SolidShapes/everyPartOfTheEmpireStateCrownIsHeldUp") = []
{
    auto parts = partsOf(empire());
    auto support = supportOf(parts, baseOf(empire()) + deck);
    check(support.numOnTheRoof == 1);
    check(support.numHeld == parts.size());
};

auto tFortHeld = test("SolidShapes/everyPartOfTheStarFortAndTheStatueIsHeldUp") = []
{
    constexpr auto fortRoof = 8.61f;
    auto& parts = fortWithTheStatue();
    check(parts.size() > fortAndPedestal().size() + 100);
    auto support = supportOf(parts, baseOf(Landmarks::fortWood()) + fortRoof);
    check(support.numHeld == parts.size());
};

auto tNoGap = test("SolidShapes/theEmpireStateMastHasNoGapAlongItsAxis") = []
{
    auto axis = empire().frame.toWorld(empire().solidsAxis);
    auto base = baseOf(empire());
    auto parts = partsOf(empire());
    auto numGaps = 0;

    for (auto height = deck; height < tip; height += 0.05f)
    {
        auto isInside = [&](const Part& part)
        { return part.contains({axis.x, base + height, axis.z}); };

        numGaps += !std::ranges::any_of(parts, isInside);
    }

    check(numGaps == 0);
};

auto tHoop = test("SolidShapes/aProfileThatEndsWhereItStartsIsOpenInside") = []
{
    auto landmark = Landmark {};
    auto hoop = Lathe {{{0.f, 3.f}, {0.f, 4.f}, {1.f, 4.f}, {1.f, 3.f}, {0.f, 3.f}}};
    auto part = partOf(landmark, {hoop});
    auto [x, z] = landmark.frame.centre;
    auto middle = baseOf(landmark) + 0.5f;

    check(isClosed(part.mesh));
    checkNormals(part);
    check(std::abs(volumeOf(part) - 7.0 * 3.14159) < 0.3);
    check(part.contains({x, middle, z + 3.5f}));
    check(!part.contains({x, middle, z}));
    check(!part.contains({x, middle, z + 4.5f}));
};

// One World Trade with only what stands on its roof.
Landmark worldTradeMast()
{
    constexpr auto oneWorldTrade = 1088469;
    auto landmark = *Landmarks::findLandmark(oneWorldTrade);
    auto [solids, thinBars] = Landmarks::oneWorldTradeMast();
    landmark.solids = std::move(solids);
    landmark.thinBars = std::move(thinBars);
    return landmark;
}

eacp::Vector<Part> barPartsOf(const Landmark& landmark)
{
    auto parts = eacp::Vector<Part> {};

    for (auto& bar: landmark.thinBars)
        parts.add(
            partOf(landmark, {Landmarks::Beam {bar.from, bar.to, bar.thickness}}));

    return parts;
}

auto tMast = test("SolidShapes/theWorldTradeMastIsClosedAndFacesOutwards") = []
{
    for (auto& part: partsOf(worldTradeMast()))
    {
        check(isClosed(part.mesh));
        check(volumeOf(part) > 0.0);
        checkNormals(part);
    }
};

auto tMastMatt = test("SolidShapes/theWorldTradeMastIsPaintedAndNotShiny") = []
{
    for (auto& solid: worldTradeMast().solids)
        check(!solid.isMetal);
};

auto tMastHeld = test("SolidShapes/theWorldTradeMastStandsOnTheRoof") = []
{
    constexpr auto roofHeight = 416.9664f;
    constexpr auto roofCorner = 32.f;
    constexpr auto mastTipAboveTheSea = 544.7f;

    auto landmark = worldTradeMast();
    auto parts = partsOf(landmark);
    parts.addFrom(barPartsOf(landmark));
    auto roof = baseOf(landmark) + roofHeight;
    auto support = supportOf(parts, roof);
    auto bounds = EACPModels::Bounds {};

    check(support.numOnTheRoof > 1);
    check(support.numHeld == parts.size());

    for (auto& part: parts)
        bounds.include(part.bounds);

    // The roof is a square whose corners are on the frame's axes.
    auto centre = landmark.frame.centre;
    auto sine = std::sin(landmark.frame.turn);
    auto cosine = std::cos(landmark.frame.turn);

    for (auto& part: parts)
        for (auto& vertex: part.mesh.vertices)
        {
            auto x = vertex.position.x - centre.x;
            auto z = vertex.position.z - centre.z;
            auto east = x * cosine - z * sine;
            auto downtown = x * sine + z * cosine;
            check(std::abs(east) + std::abs(downtown) < roofCorner);
        }

    check(bounds.minimum.y > roof - 0.3f);
    check(std::abs(bounds.maximum.y - mastTipAboveTheSea) < 0.1f);
};

auto tBarEnds = test("SolidShapes/theOpenEndsOfTheWorldTradeBarsAreHidden") = []
{
    constexpr auto deckTop = 417.0864f;

    auto landmark = worldTradeMast();
    auto base = baseOf(landmark);
    auto parts = partsOf(landmark);
    auto numSolids = parts.size();
    parts.addFrom(barPartsOf(landmark));

    auto numLoose = 0;

    for (auto bar = 0; bar < landmark.thinBars.size(); ++bar)
        for (auto& end: {landmark.thinBars[bar].from, landmark.thinBars[bar].to})
        {
            auto [x, z] = landmark.frame.toWorld({end.x, end.z});
            auto isHidden = end.y < deckTop;

            for (auto index = 0; index < parts.size() && !isHidden; ++index)
                isHidden = index != numSolids + bar
                           && parts[index].contains({x, base + end.y, z});

            numLoose += !isHidden;
        }

    check(!landmark.thinBars.empty());
    check(numLoose == 0);
};
} // namespace SolidShapesTests
