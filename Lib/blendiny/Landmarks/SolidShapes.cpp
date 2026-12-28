#include "SolidShapes.h"

#include "LoftShape.h"

#include <blendiny/Shapes/Triangulate.h>

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <cmath>

namespace blendiny::Landmarks
{
namespace
{
using Shapes::RoofDetailMesh;
using Shapes::SrgbColour;
using Shapes::Vec3;

float turnOfCopy(int copy, int copies)
{
    return eacp::Maths::radians(360.f * (float) copy / (float) copies);
}

// Faces that meet have to take their corners from here: the same sum, worked out in
// two places, can differ in its last bit.
struct StationCorners
{
    const Vec3& at(int station, int corner) const
    {
        return points[station * numPerStation + corner];
    }

    int numStations() const { return points.size() / numPerStation; }

    // Of the edge along a corner, evened out between the stations on both sides.
    Vec3 directionAt(int station, int corner) const
    {
        auto direction = Vec3 {};
        auto last = std::min(station + 1, numStations() - 1);

        for (auto to = std::max(station, 1); to <= last; ++to)
            direction =
                direction
                + eacp::Maths::normalize(at(to, corner) - at(to - 1, corner));

        return direction;
    }

    int numPerStation = 0;

    // In world space.
    eacp::Vector<Vec3> points;
};

struct SolidMesher
{
    Vec3 at(float across, float height, float outwards) const
    {
        auto [x, z] = frame.toWorld({across, outwards});
        return {x, base + height, z};
    }

    void add(const Slab& slab)
    {
        auto& outline = slab.outline;
        auto corners = StationCorners {outline.size(), {}};

        for (auto outwards: {slab.back, slab.front})
            for (auto [across, height]: outline)
                corners.points.add(at(across, height, outwards));

        auto back = [&](int corner) { return corners.at(0, corner); };
        auto front = [&](int corner) { return corners.at(1, corner); };

        for (auto last = 2; last < outline.size(); ++last)
        {
            mesh.addFace({front(0), front(last - 1), front(last)}, colour);
            mesh.addFace({back(0), back(last), back(last - 1)}, colour);
        }

        for (auto from = 0; from < outline.size(); ++from)
        {
            auto to = (from + 1) % outline.size();
            mesh.addFace({back(from), back(to), front(to), front(from)}, colour);
        }
    }

    void add(const Beam& beam)
    {
        constexpr auto steep = 0.9f;
        constexpr auto up = Vec3 {0.f, 1.f, 0.f};
        constexpr auto outwards = Vec3 {0.f, 0.f, 1.f};

        auto direction = eacp::Maths::normalize(beam.to - beam.from);
        auto reference = std::abs(direction.y) < steep ? up : outwards;
        auto side = eacp::Maths::normalize(cross(reference, direction));
        auto depth = cross(direction, side);

        auto corner = [&](const Vec3& end, int index)
        {
            auto half = beam.thickness * 0.5f;
            auto alongSide = index == 0 || index == 3 ? half : -half;
            auto alongDepth = index < 2 ? half : -half;
            auto local = end + side * alongSide + depth * alongDepth;
            return at(local.x, local.y, local.z);
        };

        auto from = [&](int index) { return corner(beam.from, index); };
        auto to = [&](int index) { return corner(beam.to, index); };

        mesh.addFace({from(3), from(2), from(1), from(0)}, colour);
        mesh.addFace({to(0), to(1), to(2), to(3)}, colour);

        for (auto index = 0; index < 4; ++index)
        {
            auto next = (index + 1) % 4;
            mesh.addFace({from(index), from(next), to(next), to(index)}, colour);
        }
    }

    void add(const Frustum& frustum)
    {
        auto corners = cornersOf(frustum);
        auto low = [&](int corner) { return corners.at(0, corner); };
        auto high = [&](int corner) { return corners.at(1, corner); };

        auto hasArea = [](const Vec3& a, const Vec3& b, const Vec3& c)
        { return a != b && b != c && c != a; };

        for (auto last = 2; last < frustum.lower.size(); ++last)
        {
            mesh.addFace({low(0), low(last), low(last - 1)}, colour);

            if (hasArea(high(0), high(last - 1), high(last)))
                mesh.addFace({high(0), high(last - 1), high(last)}, colour);
        }

        for (auto from = 0; from < frustum.lower.size(); ++from)
        {
            auto to = (from + 1) % frustum.lower.size();

            if (high(from) == high(to))
                mesh.addFace({low(from), low(to), high(to)}, colour);
            else
                mesh.addFace({low(from), low(to), high(to), high(from)}, colour);
        }
    }

    StationCorners cornersOf(const Frustum& frustum) const
    {
        auto corners = StationCorners {frustum.lower.size(), {}};

        for (auto [x, z]: frustum.lower)
            corners.points.add(at(x, frustum.bottom, z));

        auto& upper = frustum.upper;

        for (auto corner = 0; corner < upper.size(); ++corner)
        {
            auto same =
                (int) (std::ranges::find(upper, upper[corner]) - upper.begin());
            auto [x, z] = upper[corner];
            auto point = same < corner ? corners.at(1, same) : at(x, frustum.top, z);
            corners.points.add(point);
        }

        return corners;
    }

    void add(const Lathe& lathe)
    {
        auto& profile = lathe.profile;
        auto onAxis = [](const Lathe::Ring& ring)
        { return Lathe::Ring {ring.height, 0.f}; };

        for (auto upper = 1; upper < profile.size(); ++upper)
            addBand(profile[upper - 1], profile[upper], lathe.sides);

        if (profile.front() == profile.back())
            return;

        addBand(onAxis(profile.front()), profile.front(), lathe.sides);
        addBand(profile.back(), onAxis(profile.back()), lathe.sides);
    }

    void addBand(const Lathe::Ring& lower, const Lathe::Ring& upper, int sides)
    {
        auto rise = upper.height - lower.height;
        auto narrowing = lower.radius - upper.radius;
        auto length = std::hypot(rise, narrowing);

        auto firstVertex = (std::uint32_t) mesh.vertices.size();

        for (auto side = 0; side < sides; ++side)
        {
            auto turn = turnOfCopy(side, sides);
            auto sine = std::sin(turn);
            auto cosine = std::cos(turn);

            auto outwards = at(sine, 0.f, cosine) - at(0.f, 0.f, 0.f);
            auto normal = Vec3 {outwards.x * rise / length,
                                narrowing / length,
                                outwards.z * rise / length};

            for (auto& ring: {lower, upper})
                mesh.vertices.add(
                    {at(sine * ring.radius, ring.height, cosine * ring.radius),
                     eacp::Maths::normalize(normal),
                     colour});
        }

        for (auto side = 0; side < sides; ++side)
        {
            auto low = firstVertex + (std::uint32_t) side * 2;
            auto nextLow = firstVertex + (std::uint32_t) ((side + 1) % sides) * 2;

            if (lower.radius > 0.f)
                mesh.indices.add({low, nextLow, nextLow + 1});

            if (upper.radius > 0.f)
                mesh.indices.add({low, nextLow + 1, low + 1});
        }
    }

    void add(const Sweep& sweep)
    {
        auto corners = cornersOf(sweep);

        for (auto from = 0; from < sweep.section.size(); ++from)
            addBand(sweep, corners, from, (from + 1) % sweep.section.size());

        if (!sweep.isRing)
            addEnds(sweep, corners);
    }

    // The surface between two steps of the section.
    void addBand(const Sweep& sweep, const StationCorners& corners, int from, int to)
    {
        auto& end = sweep.section[to];
        auto rise = end.upwards - sweep.section[from].upwards;
        auto reach = end.outwards - sweep.section[from].outwards;
        auto firstVertex = (std::uint32_t) mesh.vertices.size();

        for (auto index = 0; index < sweep.path.size(); ++index)
        {
            auto& station = sweep.path[index];
            auto normal = eacp::Maths::normalize(
                towards(station.outwards * rise - station.upwards * reach));

            for (auto step: {from, to})
                mesh.vertices.add(
                    {corners.at(index, step), normal, end.colour.value_or(colour)});
        }

        joinPairs(firstVertex, sweep.path.size(), sweep.isRing);
    }

    // Of each four-sided face between two stations, from the earlier one's first or
    // second vertex.
    enum class Diagonal
    {
        fromFirst,
        fromSecond
    };

    // Each station has added a pair of vertices.
    void joinPairs(std::uint32_t firstVertex,
                   int numStations,
                   bool isRing,
                   Diagonal diagonal = Diagonal::fromFirst)
    {
        for (auto index = isRing ? 0 : 1; index < numStations; ++index)
        {
            auto before = (index + numStations - 1) % numStations;
            auto low = firstVertex + (std::uint32_t) before * 2;
            auto nextLow = firstVertex + (std::uint32_t) index * 2;

            if (diagonal == Diagonal::fromFirst)
            {
                mesh.indices.add({low, nextLow, nextLow + 1});
                mesh.indices.add({low, nextLow + 1, low + 1});
            }
            else
            {
                mesh.indices.add({low, nextLow, low + 1});
                mesh.indices.add({nextLow, nextLow + 1, low + 1});
            }
        }
    }

    void addEnds(const Sweep& sweep, const StationCorners& corners)
    {
        auto outline = World::Ring {};

        for (auto& step: sweep.section)
            outline.add({step.outwards, step.upwards});

        auto triangles = Shapes::triangulate(outline, {});

        for (auto index = 0; index < triangles.size(); index += 3)
        {
            auto corner = [&](int station, int offset)
            { return corners.at(station, (int) triangles[index + offset]); };

            auto start = 0;
            auto end = sweep.path.size() - 1;
            mesh.addFace({corner(start, 2), corner(start, 1), corner(start, 0)},
                         colour);
            mesh.addFace({corner(end, 0), corner(end, 1), corner(end, 2)}, colour);
        }
    }

    StationCorners cornersOf(const Sweep& sweep) const
    {
        auto corners = StationCorners {sweep.section.size(), {}};

        for (auto& station: sweep.path)
            for (auto& step: sweep.section)
            {
                auto local = station.at
                             + station.upwards * (step.upwards * station.scale)
                             + station.outwards * (step.outwards * station.scale);
                corners.points.add(at(local.x, local.y, local.z));
            }

        return corners;
    }

    void add(const Loft& loft) { addLoft(mesh, loft, frame, base, colour); }

    void add(const Screen& screen)
    {
        add(caseOf(screen));

        auto& panel = mesh.screens.create();
        panel.picture = screen.picture;
        panel.width = screen.width;
        panel.height = screen.height;

        auto numPieces = numPiecesOf(screen);

        for (auto index = 0; index <= numPieces; ++index)
        {
            auto along = ((float) index / (float) numPieces - 0.5f) * screen.width;
            auto point = stationOn(screen, along).at;
            panel.foot.add(at(point.x, point.y - screen.height * 0.5f, point.z));
        }
    }

    static bool isClosedDrum(const Screen& screen)
    {
        return screen.width + 2.f * screenRim
               >= screen.bendRadius * eacp::Maths::radians(360.f);
    }

    // So many that no piece's middle sinks into the case.
    static int numPiecesOf(const Screen& screen)
    {
        if (screen.bendRadius <= 0.f)
            return 1;

        auto turnOfPiece =
            2.f * std::acos(1.f - screenGap * 0.5f / screen.bendRadius);
        return (int) std::ceil(screen.width / screen.bendRadius / turnOfPiece);
    }

    // On the picture at the height of its middle, `along` metres to the right of it.
    static Sweep::Station stationOn(const Screen& screen, float along)
    {
        constexpr auto up = Vec3 {0.f, 1.f, 0.f};
        auto radius = screen.bendRadius;

        if (radius <= 0.f)
            return {screen.middle + Vec3 {along, 0.f, 0.f}, up, {0.f, 0.f, 1.f}};

        auto outwards =
            Vec3 {std::sin(along / radius), 0.f, std::cos(along / radius)};
        auto axis = screen.middle - Vec3 {0.f, 0.f, radius};
        return {axis + outwards * radius, up, outwards};
    }

    static Sweep caseOf(const Screen& screen)
    {
        auto halfHeight = screen.height * 0.5f + screenRim;
        auto isClosed = screen.bendRadius > 0.f && isClosedDrum(screen);
        auto width = isClosed ? screen.bendRadius * eacp::Maths::radians(360.f)
                              : screen.width + 2.f * screenRim;
        auto numPieces = numPiecesOf(screen);
        auto sweep = Sweep {{{-halfHeight, -screen.depth},
                             {-halfHeight, -screenGap},
                             {halfHeight, -screenGap},
                             {halfHeight, -screen.depth}},
                            {},
                            isClosed};

        for (auto index = 0; index < numPieces + (isClosed ? 0 : 1); ++index)
        {
            auto along = ((float) index / (float) numPieces - 0.5f) * width;
            sweep.path.add(stationOn(screen, along));
        }

        return sweep;
    }

    // Metres from the case to the picture before it.
    static constexpr auto screenGap = 0.03f;

    void add(const Archway& wall) { add(sweepOf(wall)); }

    // Runs from the wall's front to its back.
    static Sweep sweepOf(const Archway& wall)
    {
        constexpr auto up = Vec3 {0.f, 1.f, 0.f};
        constexpr auto right = Vec3 {1.f, 0.f, 0.f};
        constexpr auto shortestSide = 0.001f;

        auto sweep = Sweep {{},
                            {{{0.f, 0.f, wall.front}, up, right},
                             {{0.f, 0.f, wall.back}, up, right}}};

        auto addCorner = [&](float across, float height)
        { sweep.section.add({height, across, {}}); };

        auto addSideBelow = [&](const Slab::Corner& end)
        {
            if (end.height - wall.foot > shortestSide)
                addCorner(end.across, wall.foot);
        };

        addCorner(wall.left, wall.foot);
        addSideBelow(wall.curve.front());

        for (auto [across, height]: wall.curve)
            addCorner(across, height);

        addSideBelow(wall.curve.back());
        addCorner(wall.right, wall.foot);
        addCorner(wall.right, wall.top);
        addCorner(wall.left, wall.top);

        return sweep;
    }

    void add(const Deck& deck)
    {
        auto corners = cornersOf(deck);
        auto last = deck.path.size() - 1;

        // Split alike, so that the deck is as thick everywhere in a sloping bend.
        addDeckBand(corners,
                    lowerLeft,
                    deck.underside.value_or(colour),
                    Diagonal::fromSecond);
        addDeckBand(corners, lowerRight, colour);
        addDeckBand(corners, upperRight, deck.top.value_or(colour));
        addDeckBand(corners, upperLeft, colour);

        mesh.addFace({corners.at(0, lowerLeft),
                      corners.at(0, lowerRight),
                      corners.at(0, upperRight),
                      corners.at(0, upperLeft)},
                     colour);
        mesh.addFace({corners.at(last, upperLeft),
                      corners.at(last, upperRight),
                      corners.at(last, lowerRight),
                      corners.at(last, lowerLeft)},
                     colour);
    }

    // The side from a corner to the next.
    void addDeckBand(const StationCorners& corners,
                     int corner,
                     SrgbColour bandColour,
                     Diagonal diagonal = Diagonal::fromFirst)
    {
        auto next = (corner + 1) % numDeckCorners;
        auto firstVertex = (std::uint32_t) mesh.vertices.size();

        for (auto station = 0; station < corners.numStations(); ++station)
        {
            auto across = corners.at(station, next) - corners.at(station, corner);

            for (auto end: {corner, next})
            {
                auto normal = cross(corners.directionAt(station, end), across);
                mesh.vertices.add({corners.at(station, end),
                                   eacp::Maths::normalize(normal),
                                   bandColour});
            }
        }

        joinPairs(firstVertex, corners.numStations(), false, diagonal);
    }

    StationCorners cornersOf(const Deck& deck) const
    {
        auto corners = StationCorners {numDeckCorners, {}};

        for (auto& station: deck.path)
            for (auto corner = 0; corner < numDeckCorners; ++corner)
            {
                auto isRight = corner == lowerRight || corner == upperRight;
                auto isLower = corner == lowerLeft || corner == lowerRight;
                auto across = isRight ? station.right : station.left;
                auto [x, height, z] = station.at;

                corners.points.add(at(x + std::cos(station.heading) * across,
                                      isLower ? height - deck.depth : height,
                                      z + std::sin(station.heading) * across));
            }

        return corners;
    }

    // Counter-clockwise, seen from the start.
    enum DeckCorner
    {
        lowerLeft,
        lowerRight,
        upperRight,
        upperLeft,
        numDeckCorners
    };

    // A quarter turn has to be exact, so that the quarters share their corners.
    static Vec3 onQuarter(Vec3 point, int quarter)
    {
        for (auto turn = 0; turn < quarter; ++turn)
            point = {point.z, point.y, -point.x};

        return point;
    }

    void add(const CrossVault& vault)
    {
        auto half = vault.arch.halfWidth;
        auto foot = vault.foot;

        for (auto quarter = 0; quarter < numQuarters; ++quarter)
        {
            addQuarterRoof(vault, quarter);
            addFront(vault, quarter);
        }

        mesh.addFace({at(-half, foot, -half),
                      at(half, foot, -half),
                      at(half, foot, half),
                      at(-half, foot, half)},
                     colour);
    }

    // From the front to the diagonals.
    void addQuarterRoof(const CrossVault& vault, int quarter)
    {
        auto& arch = vault.arch;
        auto firstVertex = (std::uint32_t) mesh.vertices.size();

        for (auto step = 0; step <= vault.steps; ++step)
        {
            auto turn = turnOfStep(step, vault.steps);
            auto [across, height] = arch.at(turn);
            auto normal = Vec3 {
                std::sin(turn) * arch.rise, std::cos(turn) * arch.halfWidth, 0.f};

            for (auto outwards: {arch.halfWidth, std::abs(across)})
            {
                auto local = onQuarter({across, height, outwards}, quarter);
                mesh.vertices.add(
                    {at(local.x, local.y, local.z),
                     eacp::Maths::normalize(towards(onQuarter(normal, quarter))),
                     colour});
            }
        }

        for (auto step = 0; step < vault.steps; ++step)
        {
            auto front = firstVertex + (std::uint32_t) step * 2;
            auto back = front + 1;

            if (step + 1 < vault.steps)
                mesh.indices.add({front, front + 2, back + 2});

            if (step > 0)
                mesh.indices.add({front, back + 2, back});
        }
    }

    void addFront(const CrossVault& vault, int quarter)
    {
        auto& arch = vault.arch;
        auto normal = towards(onQuarter({0.f, 0.f, 1.f}, quarter));
        auto firstVertex = (std::uint32_t) mesh.vertices.size();

        auto addVertex = [&](float across, float height)
        {
            auto local = onQuarter({across, height, arch.halfWidth}, quarter);
            mesh.vertices.add({at(local.x, local.y, local.z), normal, colour});
        };

        addVertex(-arch.halfWidth, vault.foot);
        addVertex(arch.halfWidth, vault.foot);

        for (auto step = vault.steps; step >= 0; --step)
        {
            auto [across, height] = arch.at(turnOfStep(step, vault.steps));
            addVertex(across, height);
        }

        for (auto next = 1u; next < (std::uint32_t) vault.steps + 2; ++next)
            mesh.indices.add(
                {firstVertex, firstVertex + next, firstVertex + next + 1});
    }

    // The same on both sides of the top, to the last bit.
    static float turnOfStep(int step, int steps)
    {
        return eacp::Maths::radians(90.f) * (float) (2 * step - steps)
               / (float) steps;
    }

    Vec3 towards(const Vec3& direction) const
    {
        auto [x, z] = Frame {{}, frame.turn}.toWorld({direction.x, direction.z});
        return {x, direction.y, z};
    }

    static constexpr auto numQuarters = 4;

    RoofDetailMesh& mesh;

    // Its centre is on the axis, and its z points outwards.
    Frame frame;

    // Metres above sea level.
    float base = 0.f;

    SrgbColour colour;
};
} // namespace

Slab::Corner Arch::at(float turn) const
{
    return {halfWidth * std::sin(turn), springing() + rise * std::cos(turn)};
}

float Arch::heightAt(float across) const
{
    auto share = across / halfWidth;
    return springing() + rise * std::sqrt(1.f - share * share);
}

Slab box(const Vec3& middle, const Vec3& size)
{
    auto left = middle.x - size.x * 0.5f;
    auto right = middle.x + size.x * 0.5f;
    auto bottom = middle.y - size.y * 0.5f;
    auto top = middle.y + size.y * 0.5f;

    return {.outline = {{left, bottom}, {right, bottom}, {right, top}, {left, top}},
            .back = middle.z - size.z * 0.5f,
            .front = middle.z + size.z * 0.5f};
}

void addSolids(RoofDetailMesh& mesh,
               const Landmark& landmark,
               const World::Terrain& terrain)
{
    auto& frame = landmark.frame;
    auto base = terrain.heightAt(frame.centre);

    addSolids(mesh,
              landmark.solids,
              {frame.toWorld(landmark.solidsAxis), frame.turn},
              base);

    for (auto& group: landmark.solidGroups)
        for (auto& place: group.places)
            addSolids(mesh,
                      group.solids,
                      {frame.toWorld(place.centre), frame.turn + place.turn},
                      base);
}

void addSolids(RoofDetailMesh& mesh,
               const eacp::Vector<Solid>& solids,
               const Frame& axis,
               float base)
{
    for (auto& solid: solids)
    {
        auto firstVertex = mesh.vertices.size();

        for (auto copy = 0; copy < solid.copies; ++copy)
        {
            auto turn = axis.turn + solid.firstTurn + turnOfCopy(copy, solid.copies);
            auto mesher =
                SolidMesher {mesh, {axis.centre, turn}, base, solid.colour};

            std::visit([&](auto& shape) { mesher.add(shape); }, solid.shape);
        }

        for (auto index = firstVertex; index < mesh.vertices.size(); ++index)
            mesh.vertices[index].isMetal = solid.isMetal;
    }
}
} // namespace blendiny::Landmarks
