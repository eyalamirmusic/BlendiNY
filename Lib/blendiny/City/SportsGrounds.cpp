// Ported from Manhattan's city/amenities.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "SportsGrounds.h"

#include "RoadPaint.h"
#include "SlopeProbe.h"

#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Render/GroundCover.h>
#include <blendiny/Shapes/RoadMarkingMesh.h>
#include <blendiny/World/Angles.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace blendiny::City
{
using Render::GroundCover;
using Render::StreetObjectShape;
using Render::Vec3;
using World::Amenity;
using World::AmenityKind;
using World::PointXZ;

namespace
{
// Metres above the terrain. The ground's own surfaces end at 0.019.
constexpr auto courtLevel = 0.033f;
constexpr auto upperLevel = 0.045f;
constexpr auto courtLineLevel = 0.048f;

constexpr auto courtWhite = 0xf4eee2u;
constexpr auto fencePaint = 0x303e39u;
constexpr auto courtEnds = std::array {-1.f, 1.f};
constexpr auto fullCircle = 2.f * World::halfTurn;
constexpr auto handballWallDepth = 0.302f;
constexpr auto goalThickness = 0.13f;

struct CourtFence
{
    float z = 0.f;
    float width = 0.f;
    float height = 2.933f;
};

eacp::Vector<CourtFence> fencesOf(const Amenity& amenity)
{
    if (amenity.kind == AmenityKind::BaseballField && amenity.flags != 0)
        return {{-2.146f, amenity.width * 1.272f, std::min(amenity.width, 4.357f)}};

    auto fences = eacp::Vector<CourtFence> {};
    const auto isFenced = amenity.kind == AmenityKind::BasketballCourt
                          || amenity.kind == AmenityKind::HalfBasketballCourt
                          || amenity.kind == AmenityKind::TennisCourt
                          || amenity.kind == AmenityKind::VolleyballCourt;

    for (auto end: courtEnds)
        if (isFenced && (amenity.flags & (end > 0.f ? 2 : 1)) != 0)
            fences.add(
                {end * (amenity.depth * 0.5f - 0.087f), amenity.width * 0.946f});

    return fences;
}

// Of the lines around a basketball court, along and across it.
struct BasketballLines
{
    explicit BasketballLines(const Amenity& court)
        : isHalf(court.kind == AmenityKind::HalfBasketballCourt)
        , width(court.width * 0.919f)
        , length(court.depth * 0.908f)
        , basket(length * 0.5f - std::min(1.51f, length * 0.137f))
        , pole(std::min(basket + Render::hoopReach, court.depth * 0.5f - 0.157f))
    {
    }

    bool isHalf = false;
    float width = 0.f;
    float length = 0.f;

    // Metres from the middle. On the shortest courts the pole stands at the edge, and
    // the basket hangs a little further in than its lines.
    float basket = 0.f;
    float pole = 0.f;
};

// Around a volleyball court, which has no surface of its own.
struct VolleyballLines
{
    explicit VolleyballLines(const Amenity& court)
        : width(std::min(court.width * 0.955f, 9.f))
        , length(std::min(court.depth * 0.943f, 18.f))
    {
    }

    float width = 0.f;
    float length = 0.f;
};

// Of a hockey rink. Its goals open towards the middle.
struct HockeyRink
{
    static constexpr auto goalWidth = 1.86f;
    static constexpr auto goalHeight = 1.22f;

    explicit HockeyRink(const Amenity& amenity)
        : width(std::min(amenity.width * 0.943f, 76.f))
        , length(std::min(amenity.depth * 0.925f, 113.f))
        , goalDepth(std::min(1.82f, (amenity.depth - length) * 0.442f))
    {
    }

    float width = 0.f;
    float length = 0.f;
    float goalDepth = 0.f;
};

// Of soccer and football.
struct PlayingField
{
    explicit PlayingField(const Amenity& amenity)
        : width(std::min(amenity.width * 0.943f, 76.f))
        , length(std::min(amenity.depth * 0.925f, 113.f))
        , goalWidth(std::min(7.32f, width * 0.225f))
        , goalHeight(std::min(2.44f, width * 0.087f))
    {
    }

    float width = 0.f;
    float length = 0.f;
    float goalWidth = 0.f;
    float goalHeight = 0.f;
};

float handballWallOf(const Amenity& court)
{
    return court.depth * 0.5f - 0.178f;
}

bool isLargePlayground(const Amenity& amenity)
{
    return amenity.kind == AmenityKind::Playground && amenity.width > 7.2f;
}

PointXZ playTowerOf(const Amenity& playground)
{
    return {isLargePlayground(playground) ? -playground.width * 0.218f : 0.f,
            -playground.depth * 0.193f};
}

// Beside the first tower, and joined to it by a bridge.
struct SecondTowerPlace
{
    PointXZ tower;
    PointXZ bridge;
};

// Blendi's own, so that each court has its colours.
std::uint32_t varietyOf(const Amenity& amenity)
{
    const auto scaled = [](float coordinate, double scale)
    { return (std::uint32_t) (int) std::floor(coordinate * scale + 0.5); };

    return (1942971u * scaled(amenity.position.x, 11.0))
           ^ (1394749u * scaled(amenity.position.z, 9.0));
}

// Large playgrounds have either this or swings.
struct ClimbingPlace
{
    PointXZ frame;
    PointXZ monkeyBars;
};

std::optional<ClimbingPlace> climbingPlaceOf(const Amenity& playground)
{
    if (!isLargePlayground(playground) || varietyOf(playground) % 3 != 1)
        return {};

    const auto x = playground.width * 0.181f;
    return ClimbingPlace {.frame = {x, -playground.depth * 0.149f},
                          .monkeyBars = {x, playground.depth * 0.157f}};
}

std::optional<PointXZ> swingsOf(const Amenity& playground)
{
    if (!isLargePlayground(playground) || climbingPlaceOf(playground))
        return {};

    return PointXZ {playground.width * 0.19f, playground.depth * 0.178f};
}

std::optional<SecondTowerPlace> secondTowerOf(const Amenity& playground)
{
    if (!swingsOf(playground))
        return {};

    const auto z = playTowerOf(playground).z;
    return SecondTowerPlace {.tower = {playground.width * 0.197f, z},
                             .bridge = {0.f, z}};
}

// Every large playground has one bench, and its record's flag adds the second.
eacp::Vector<PointXZ> playgroundBenchesOf(const Amenity& playground)
{
    if (!isLargePlayground(playground))
        return {};

    const auto z = playground.depth * 0.437f;
    auto benches = eacp::Vector<PointXZ> {{-1.491f, z}};

    if (playground.flags != 0)
        benches.add({1.583f, z});

    return benches;
}

// The two squares of the 9/11 Memorial, larger than any pool for swimming.
bool isMemorialPool(const Amenity& pool)
{
    return std::min(pool.width, pool.depth) > 50.f;
}

bool isInCentralPark(PointXZ place)
{
    return place.x > -1770.f && place.x < -312.f && place.z > -9150.f
           && place.z < -4980.f;
}

// Mostly green in Central Park, and mostly brown elsewhere.
std::uint32_t benchPaintOf(const Amenity& bench)
{
    constexpr auto greens = std::array {0x41705cu, 0x497565u, 0x305545u};
    constexpr auto browns = std::array {0xba8961u, 0xb28965u, 0x966c50u, 0xae754au};

    const auto variety = varietyOf(bench);
    const auto isGreen =
        isInCentralPark(bench.position) ? variety % 5 != 0 : variety % 3 == 1;

    return isGreen ? greens[variety % greens.size()]
                   : browns[variety % browns.size()];
}

// The original's grain takes an eighth of the light.
Shapes::SrgbColour wornColourOf(std::uint32_t srgb)
{
    const auto channel = [&](int shift)
    {
        return (std::uint8_t) std::lround((float) ((srgb >> shift) & 0xffu)
                                          * 0.943f);
    };

    return {channel(16), channel(8), channel(0)};
}

class GroundsBuilder
{
public:
    explicit GroundsBuilder(const World::Terrain& terrainToUse)
        : terrain(terrainToUse)
    {
    }

    void add(const Amenity& amenity)
    {
        frame = frameOf(amenity);
        variety = varietyOf(amenity);
        cover = GroundCover::Playing;

        if (amenity.kind == AmenityKind::BasketballCourt
            || amenity.kind == AmenityKind::HalfBasketballCourt)
            addBasketballCourt(amenity);
        else if (amenity.kind == AmenityKind::TennisCourt)
            addTennisCourt(amenity);
        else if (amenity.kind == AmenityKind::HandballCourt)
            addHandballCourt(amenity);
        else if (amenity.kind == AmenityKind::SoccerField
                 || amenity.kind == AmenityKind::FootballField)
            addField(amenity);
        else if (amenity.kind == AmenityKind::BaseballField)
            addDiamond(amenity);
        else if (amenity.kind == AmenityKind::Playground)
            addPlayground(amenity);
        else if (amenity.kind == AmenityKind::VolleyballCourt)
            addVolleyballCourt(amenity);
        else if (amenity.kind == AmenityKind::Pool)
            addPool(amenity);
        else if (amenity.kind == AmenityKind::HockeyRink)
            addHockeyRink(amenity);

        for (const auto& fence: fencesOf(amenity))
            addFence(fence);
    }

    SportsGrounds finish()
    {
        for (const auto& vertex: surfaces.vertices)
        {
            const auto stroke = (int) vertex.stroke;
            const auto [red, green, blue] = *surfaces.strokes[stroke].colour;

            grounds.surfaces.addVertex(
                {vertex.x, vertex.y, vertex.z},
                {vertex.normalX, vertex.normalY, vertex.normalZ},
                Render::covered(Render::Color::fromRGBA8(red, green, blue),
                                covers[stroke]));
        }

        grounds.surfaces.indices = surfaces.indices;
        const auto firstOfWalls = (std::uint32_t) grounds.surfaces.vertices.size();

        for (const auto& [position, normal, colour, isMetal]: walls.vertices)
            grounds.surfaces.addVertex(
                position,
                normal,
                Render::Color::fromRGBA8(colour.red, colour.green, colour.blue));

        for (auto index: walls.indices)
            grounds.surfaces.indices.add(firstOfWalls + index);

        grounds.lines = roadPaintOf(lines);
        return std::move(grounds);
    }

private:
    Vec3 onGround(PointXZ local) const
    {
        const auto place = frame.toWorld(local);
        return {place.x, terrain.heightAt(place), place.z};
    }

    void addStrip(Shapes::RoadMarkingMesh& mesh,
                  PointXZ from,
                  PointXZ to,
                  float width,
                  std::uint32_t colour,
                  float level)
    {
        const auto x = to.x - from.x;
        const auto z = to.z - from.z;

        Shapes::addPaintedRectangle(
            mesh,
            {.centre = frame.toWorld({from.x + x * 0.5f, from.z + z * 0.5f}),
             .yaw = frame.turn + std::atan2(x, z),
             .width = width,
             .length = std::hypot(x, z),
             .colour = wornColourOf(colour),
             .level = level},
            terrain);
    }

    void addSurface(PointXZ from,
                    PointXZ to,
                    float width,
                    std::uint32_t colour,
                    float level = courtLevel)
    {
        addStrip(surfaces, from, to, width, colour, level);
        covers.add(cover);
    }

    // Twelve-sided, of bars from side to side.
    void addDisc(PointXZ centre, float radius, std::uint32_t colour)
    {
        constexpr auto numBars = 6;
        constexpr auto halfSide = World::halfTurn / (2.f * numBars);

        for (auto bar = 0; bar < numBars; ++bar)
        {
            const auto angle = World::halfTurn * (float) bar / numBars;
            const auto x = radius * std::cos(halfSide) * std::sin(angle);
            const auto z = radius * std::cos(halfSide) * std::cos(angle);

            addSurface({centre.x - x, centre.z - z},
                       {centre.x + x, centre.z + z},
                       2.f * radius * std::sin(halfSide),
                       colour,
                       upperLevel);
        }
    }

    void addLine(PointXZ from,
                 PointXZ to,
                 std::uint32_t colour = courtWhite,
                 float width = 0.076f)
    {
        addStrip(lines, from, to, width, colour, courtLineLevel);
    }

    // In two halves each way, as no stroke of paint may reach further.
    void addOutline(PointXZ centre,
                    float width,
                    float length,
                    std::uint32_t colour = courtWhite,
                    float thickness = 0.077f)
    {
        const auto x = (width + thickness) * 0.5f;
        const auto z = length * 0.5f;

        for (auto side: courtEnds)
            for (auto half: courtEnds)
            {
                addLine({centre.x, centre.z + side * z},
                        {centre.x + half * x, centre.z + side * z},
                        colour,
                        thickness);
                addLine({centre.x + side * width * 0.5f, centre.z},
                        {centre.x + side * width * 0.5f, centre.z + half * z},
                        colour,
                        thickness);
            }
    }

    // Radians from plus z towards plus x.
    void addArc(PointXZ centre,
                float radius,
                float start,
                float sweep,
                std::uint32_t colour = courtWhite,
                float width = 0.073f)
    {
        const auto steps = std::max(12, (int) std::ceil(sweep * 7.f));

        const auto pointAt = [&](int step)
        {
            const auto angle = start + sweep * (float) step / (float) steps;
            return PointXZ {centre.x + radius * std::sin(angle),
                            centre.z + radius * std::cos(angle)};
        };

        for (auto step = 0; step < steps; ++step)
            addLine(pointAt(step), pointAt(step + 1), colour, width);
    }

    void addRod(const Vec3& from,
                const Vec3& to,
                float thickness,
                std::uint32_t colour,
                std::optional<float> farThickness = {})
    {
        grounds.rods.add({.from = from,
                          .to = to,
                          .thickness = thickness,
                          .farThickness = farThickness,
                          .colour = Render::Color::fromRGB(colour)});
    }

    // Diamonds from one foot to the other, of wires that lean both ways.
    void addWires(const Vec3& from,
                  const Vec3& to,
                  float height,
                  float spacing,
                  std::uint32_t colour)
    {
        constexpr auto thickness = 0.0065f;
        const auto length = std::hypot(to.x - from.x, to.z - from.z);

        for (auto foot = 0.5f * spacing - height; foot < length; foot += spacing)
            for (auto isMirrored: {false, true})
            {
                const auto pointAt = [&](float rise)
                {
                    const auto along = foot + rise;
                    const auto share =
                        (isMirrored ? length - along : along) / length;
                    return from + (to - from) * share + Vec3 {0.f, rise, 0.f};
                };

                addRod(pointAt(std::max(0.f, -foot)),
                       pointAt(std::min(height, length - foot)),
                       thickness,
                       colour,
                       0.f);
            }
    }

    void addFence(const CourtFence& fence)
    {
        constexpr auto widestPanel = 2.96f;
        const auto top = Vec3 {0.f, fence.height, 0.f};
        const auto numPanels = (int) std::ceil(fence.width / widestPanel);
        auto last = Vec3 {};

        for (auto post = 0; post <= numPanels; ++post)
        {
            const auto share = (float) post / (float) numPanels - 0.5f;
            const auto foot = onGround({fence.width * share, fence.z});
            addRod(foot, foot + top, 0.096f, fencePaint);

            if (post > 0)
            {
                addRod(last + top, foot + top, 0.076f, fencePaint);
                addWires(last, foot, fence.height, 0.2f, 0x495854u);
            }

            last = foot;
        }
    }

    void addBasketballCourt(const Amenity& court)
    {
        constexpr auto paints =
            std::array {0x486d6cu, 0x51716au, 0x436878u, 0x416463u, 0x536268u};
        constexpr auto keyPaints =
            std::array {0x365c70u, 0xa35641u, 0x365973u, 0x8e6751u};
        constexpr auto cream = 0xeee9d4u;

        const auto [isHalf, w, d, basket, pole] = BasketballLines {court};
        const auto keyWidth = std::min(w * 0.58f, 4.78f);
        const auto keyLength = std::min(5.66f, d * (isHalf ? 0.523f : 0.336f));
        const auto arc = std::min({w * 0.47f, 6.62f, d * (isHalf ? 0.62f : 0.401f)});

        addSurface({0.f, -court.depth * 0.5f},
                   {0.f, court.depth * 0.5f},
                   court.width,
                   paints[variety % paints.size()]);
        addOutline({}, w, d, cream);

        if (!isHalf)
        {
            addLine({-w * 0.5f, 0.f}, {w * 0.5f, 0.f}, cream);
            addArc({}, std::min(1.805f, d * 0.102f), 0.f, fullCircle, cream);
        }

        for (auto end: courtEnds)
        {
            if (isHalf && end < 0.f)
                continue;

            const auto baseline = end * d * 0.5f;
            const auto freeThrow = baseline - end * keyLength;

            addSurface({0.f, freeThrow},
                       {0.f, baseline},
                       keyWidth,
                       keyPaints[variety % keyPaints.size()],
                       upperLevel);
            addOutline(
                {0.f, (freeThrow + baseline) * 0.5f}, keyWidth, keyLength, cream);
            addArc({0.f, freeThrow},
                   std::min(1.76f, keyWidth * 0.375f),
                   0.f,
                   fullCircle,
                   cream);

            if (arc <= 2.63f)
                continue;

            addArc({0.f, end * basket},
                   arc,
                   end * World::quarterTurn,
                   World::halfTurn,
                   cream);

            for (auto side: courtEnds)
                addLine({side * arc, baseline}, {side * arc, end * basket}, cream);
        }
    }

    void addTennisCourt(const Amenity& court)
    {
        const auto w = std::min(court.width * 0.955f, 10.97f);
        const auto d = std::min(court.depth * 0.943f, 23.77f);
        const auto singles = w * 0.375f;
        const auto service = d * 0.269f;

        addSurface({0.f, -court.depth * 0.5f},
                   {0.f, court.depth * 0.5f},
                   court.width,
                   0x417057u);
        addSurface({0.f, -d * 0.5f},
                   {0.f, d * 0.5f},
                   w,
                   variety % 4 == 0 ? 0x9b6047u : 0x436b8bu,
                   upperLevel);
        addOutline({}, w, d);
        addLine({0.f, -service}, {0.f, service});

        for (auto side: courtEnds)
        {
            addLine({side * singles, -d * 0.5f}, {side * singles, d * 0.5f});
            addLine({-singles, side * service}, {singles, side * service});
        }

        addNet(court,
               {.top = 1.074f, .postPaint = fencePaint, .meshPaint = 0x282b27u});
    }

    struct Net
    {
        // Metres above the ground.
        float bottom = 0.f;
        float top = 0.f;

        std::uint32_t postPaint = 0;
        std::uint32_t meshPaint = 0;
    };

    // Across the middle, from post to post. It follows the ground.
    void addNet(const Amenity& court, const Net& net)
    {
        constexpr auto cordThickness = 0.048f;
        const auto top = Vec3 {0.f, net.top, 0.f};
        const auto bottom = Vec3 {0.f, net.bottom, 0.f};
        const auto middle = onGround({});

        for (auto side: courtEnds)
        {
            const auto foot = onGround({side * (court.width * 0.5f - 0.078f), 0.f});

            addRod(foot, foot + top, 0.124f, net.postPaint);
            addRod(middle + top, foot + top, cordThickness, courtWhite);
            addWires(middle + bottom,
                     foot + bottom,
                     net.top - net.bottom,
                     0.12f,
                     net.meshPaint);

            if (net.bottom > 0.f)
                addRod(middle + bottom,
                       foot + bottom,
                       0.5f * cordThickness,
                       courtWhite);
        }
    }

    void addVolleyballCourt(const Amenity& court)
    {
        constexpr auto navy = 0x15435cu;
        constexpr auto border = 0x21497fu;
        constexpr auto attackLine = 0x225687u;
        const auto [w, d] = VolleyballLines {court};

        addOutline({}, w, d, border);
        addLine({-w * 0.5f, 0.f}, {w * 0.5f, 0.f}, navy);

        for (auto end: courtEnds)
            addLine(
                {-w * 0.5f, end * d / 6.f}, {w * 0.5f, end * d / 6.f}, attackLine);

        addNet(court,
               {.bottom = 1.453f,
                .top = 2.419f,
                .postPaint = navy,
                .meshPaint = 0xdee2ddu});
    }

    void addPool(const Amenity& pool)
    {
        constexpr auto laneWidth = 2.453f;
        constexpr auto numFloats = 18;
        const auto w = pool.width;
        const auto d = pool.depth;
        const auto numLanes = std::max(1, (int) std::floor(w / laneWidth));
        const auto lane = w / (float) numLanes;

        cover = GroundCover::Water;

        if (isMemorialPool(pool))
        {
            addSurface({0.f, -d * 0.5f}, {0.f, d * 0.5f}, w, 0x34525au);
            addOutline({}, w, d, 0x4a4641u, 0.9f);
            return;
        }

        addSurface({0.f, -d * 0.5f}, {0.f, d * 0.5f}, w, 0x58a8adu);
        addOutline({}, w, d, 0xd2c8acu, 0.29f);

        for (auto index = 0; index < numLanes; ++index)
        {
            const auto start = lane * (float) index - w * 0.5f;
            const auto middle = start + lane * 0.5f;
            addLine({middle, -d * 0.357f}, {middle, d * 0.357f}, 0x306d81u, 0.143f);

            if (index == 0)
                continue;

            for (auto item = 0; item < numFloats; ++item)
            {
                const auto z = d * (0.054f * (float) item - 0.486f);
                addLine({start, z},
                        {start, z + d * 0.054f},
                        item % 2 == 0 ? 0xc54a34u : courtWhite,
                        0.079f);
            }
        }
    }

    void addHockeyRink(const Amenity& amenity)
    {
        constexpr auto navy = 0x15435cu;
        constexpr auto red = 0xa44532u;
        const auto rink = HockeyRink {amenity};
        const auto w = rink.width;
        const auto d = rink.length;

        addSurface({0.f, -d * 0.5f}, {0.f, d * 0.5f}, w, 0x799394u);
        addOutline({}, w, d, courtWhite, 0.133f);
        addLine({-w * 0.5f, 0.f}, {w * 0.5f, 0.f}, red, 0.14f);
        addArc({}, std::min(9.15f, w * 0.144f), 0.f, fullCircle, navy, 0.125f);

        for (auto end: courtEnds)
        {
            const auto blueLine = end * d * 0.155f;
            addLine({-w * 0.5f, blueLine}, {w * 0.5f, blueLine}, navy, 0.23f);

            for (auto side: courtEnds)
                addArc({side * w * 0.231f, end * d * 0.285f},
                       std::min(4.48f, w * 0.187f),
                       0.f,
                       fullCircle,
                       red,
                       0.096f);

            addHockeyGoal(end, rink);
        }
    }

    // With a net at its back and sides.
    void addHockeyGoal(float end, const HockeyRink& rink)
    {
        constexpr auto paint = 0xb74832u;
        constexpr auto thickness = 0.104f;
        constexpr auto backHeight = 0.74f * HockeyRink::goalHeight;
        constexpr auto mesh = 0.12f;
        constexpr auto top = Vec3 {0.f, HockeyRink::goalHeight, 0.f};
        constexpr auto backTop = Vec3 {0.f, backHeight, 0.f};

        const auto front = end * rink.length * 0.5f;
        const auto back = front + end * rink.goalDepth;

        const auto footAt = [&](float side, float z)
        { return onGround({side * HockeyRink::goalWidth * 0.5f, z}); };

        for (auto side: courtEnds)
        {
            const auto post = footAt(side, front);
            const auto brace = footAt(side, back);
            addRod(post, post + top, thickness, paint);
            addRod(brace, brace + backTop, 0.6f * thickness, paint);
            addRod(post + top, brace + backTop, 0.6f * thickness, paint);
            addWires(post, brace, backHeight, mesh, courtWhite);
        }

        const auto left = footAt(-1.f, back);
        const auto right = footAt(1.f, back);
        addRod(
            footAt(-1.f, front) + top, footAt(1.f, front) + top, thickness, paint);
        addRod(left + backTop, right + backTop, 0.7f * thickness, paint);
        addWires(left, right, backHeight, mesh, courtWhite);
    }

    void addHandballCourt(const Amenity& court)
    {
        constexpr auto belowGround = 0.3f;
        const auto w = court.width;
        const auto d = court.depth;
        const auto z = handballWallOf(court);
        const auto height = std::min(w * 0.729f, 4.928f);

        addSurface({0.f, -d * 0.5f}, {0.f, d * 0.5f}, w, 0x69726du);
        addOutline({0.f, -0.153f}, w - 0.41f, d - 0.82f, 0xe1e1d3u);

        for (auto share: {-0.123f, -0.233f})
            addLine({-w * 0.5f + 0.156f, d * share}, {w * 0.5f - 0.156f, d * share});

        const auto wall = eacp::Vector<Landmarks::Solid> {
            {.shape = Landmarks::box({0.f, (height - belowGround) * 0.5f, z},
                                     {w, height + belowGround, handballWallDepth}),
             .colour = wornColourOf(0xa49e91u)},
            {.shape = Landmarks::box({0.f, height - 0.068f, z},
                                     {w + 0.016f, 0.151f, 0.33f}),
             .colour = wornColourOf(0x706c61u)}};

        Landmarks::addSolids(walls, wall, frame, onGround({0.f, z}).y);
    }

    void addField(const Amenity& amenity)
    {
        constexpr auto numBands = 10;
        constexpr auto thickness = 0.13f;
        const auto [w, d, goalWidth, goalHeight] = PlayingField {amenity};
        const auto areaLength = std::min(16.49f, d * 0.17f);
        const auto areaWidth = std::min(40.3f, w * 0.64f);

        cover = GroundCover::Turf;

        for (auto band = 0; band < numBands; ++band)
            addSurface({0.f, d * ((float) band / numBands - 0.5f)},
                       {0.f, d * ((float) (band + 1) / numBands - 0.5f)},
                       w,
                       band % 2 == 0 ? 0x638f4eu : 0x5e8847u);

        addOutline({}, w, d, courtWhite, thickness);
        addLine({-w * 0.5f, 0.f}, {w * 0.5f, 0.f}, courtWhite, thickness);

        if (amenity.kind == AmenityKind::FootballField)
        {
            for (auto line = 1; line <= 5; ++line)
                for (auto end: courtEnds)
                {
                    const auto z = end * (float) line * 0.081f * d;
                    addLine({-w * 0.5f, z}, {w * 0.5f, z}, courtWhite, thickness);
                }

            return;
        }

        addArc(
            {}, std::min(9.15f, w * 0.144f), 0.f, fullCircle, courtWhite, thickness);

        for (auto end: courtEnds)
        {
            addOutline({0.f, end * (d - areaLength) * 0.5f},
                       areaWidth,
                       areaLength,
                       courtWhite,
                       thickness);
            addOutline({0.f, end * (d * 0.5f - areaLength / 6.f)},
                       areaWidth * 0.448f,
                       areaLength / 3.f,
                       courtWhite,
                       thickness);

            const auto top = Vec3 {0.f, goalHeight, 0.f};
            const auto left = onGround({-goalWidth * 0.5f, end * d * 0.5f});
            const auto right = onGround({goalWidth * 0.5f, end * d * 0.5f});
            addRod(left, left + top, goalThickness, courtWhite);
            addRod(right, right + top, goalThickness, courtWhite);
            addRod(left + top, right + top, goalThickness, courtWhite);
        }
    }

    // Home plate is at the frame's centre.
    void addDiamond(const Amenity& field)
    {
        constexpr auto clay = 0xb3825bu;
        constexpr auto baseSize = 0.45f;
        const auto d = field.depth;

        const auto addBase = [&](PointXZ middle)
        {
            addLine({middle.x, middle.z - baseSize * 0.5f},
                    {middle.x, middle.z + baseSize * 0.5f},
                    courtWhite,
                    baseSize);
        };

        cover = GroundCover::Trail;
        addDisc({0.f, d * 0.504f}, d * 0.115f, clay);
        addDisc({}, std::min(d * 0.092f, 1.62f), clay);

        for (auto side: courtEnds)
        {
            const auto base = PointXZ {side * d * 0.45f, d * 0.5f};
            addSurface({}, base, d * 0.078f, clay, upperLevel);
            addSurface(base, {0.f, d}, d * 0.078f, clay, upperLevel);
            addDisc(base, d * 0.061f, clay);
            addLine({}, base, courtWhite, 0.104f);
            addBase(base);
        }

        addBase({});
        addBase({0.f, d});
    }

    void addPlayground(const Amenity& playground)
    {
        constexpr auto softGround = 0x6e826bu;
        const auto w = playground.width;
        const auto d = playground.depth;

        addSurface({0.f, -d * 0.5f},
                   {0.f, d * 0.5f},
                   w,
                   variety % 2 != 0 ? 0x48585au : 0x506767u);
        addDisc(playTowerOf(playground),
                std::min(w * 0.215f, d * 0.187f),
                variety % 3 != 0 ? 0x457c84u : 0x865448u);

        if (const auto swings = swingsOf(playground))
            addDisc(*swings, 1.36f, softGround);

        if (climbingPlaceOf(playground))
            addDisc({w * 0.214f, d * 0.164f}, 1.36f, softGround);
    }

    const World::Terrain& terrain;
    SportsGrounds grounds;

    Landmarks::Frame frame;
    std::uint32_t variety = 0;
    GroundCover cover = GroundCover::Playing;

    Shapes::RoadMarkingMesh surfaces;

    // One per stroke of `surfaces`.
    eacp::Vector<GroundCover> covers;

    Shapes::RoadMarkingMesh lines;
    Shapes::RoofDetailMesh walls;
};

// `feet`: metres from the object's middle, along its own axes.
void standOnFeet(Render::StreetObject& object,
                 PointXZ feet,
                 const World::Terrain& terrain)
{
    constexpr auto steepest = 0.4f;
    const auto place = PointXZ {object.foot.x, object.foot.z};

    object.slopeAlongX = SlopeProbe {terrain, place, feet.x, steepest}.along(
        World::localXAxis(object.yaw));
    object.slopeAlongZ = SlopeProbe {terrain, place, feet.z, steepest}.along(
        World::localZAxis(object.yaw));
}
} // namespace

Landmarks::Frame frameOf(const Amenity& amenity)
{
    return {.centre = amenity.position, .turn = amenity.yaw};
}

SportsGrounds sportsGroundsOf(const World::Tile& tile, const World::Terrain& terrain)
{
    auto builder = GroundsBuilder {terrain};

    for (const auto& amenity: tile.amenities)
        builder.add(amenity);

    return builder.finish();
}

eacp::Vector<Render::StreetObject> sportsObjectsOf(const Amenity& amenity,
                                                   const World::Terrain& terrain)
{
    constexpr auto benchFeet = PointXZ {0.73f, 0.2f};

    auto objects = eacp::Vector<Render::StreetObject> {};

    const auto add =
        [&](StreetObjectShape shape, PointXZ local, float turn, std::uint32_t tint)
    {
        const auto place = frameOf(amenity).toWorld(local);
        objects.add(
            {.shape = shape,
             .foot = {place.x, terrain.heightAt(place) + courtLevel, place.z},
             .yaw = amenity.yaw + turn,
             .tint = tint});
    };

    if (amenity.kind == AmenityKind::BasketballCourt
        || amenity.kind == AmenityKind::HalfBasketballCourt)
    {
        const auto court = BasketballLines {amenity};
        add(StreetObjectShape::BasketballHoop,
            {0.f, court.pole},
            World::halfTurn,
            fencePaint);

        if (!court.isHalf)
            add(StreetObjectShape::BasketballHoop,
                {0.f, -court.pole},
                0.f,
                fencePaint);
    }

    if (amenity.kind == AmenityKind::Playground)
    {
        const auto paintAt = [&](std::uint32_t index)
        { return Render::playPaints[index % Render::playPaints.size()]; };

        const auto variety = varietyOf(amenity);
        const auto paint = paintAt(variety);
        const auto railingPaint = paintAt(variety + 1);
        const auto climbing = climbingPlaceOf(amenity);
        const auto tower = playTowerOf(amenity);

        if (!isLargePlayground(amenity))
        {
            add(StreetObjectShape::LowPlayFrame, tower, 0.f, railingPaint);
            add(StreetObjectShape::LowPlayDeck, tower, 0.f, paint);
        }
        else
        {
            add(climbing ? StreetObjectShape::PlayFrame
                         : StreetObjectShape::RoofedPlayFrame,
                tower,
                0.f,
                railingPaint);
            add(StreetObjectShape::PlayDeck, tower, 0.f, paint);
        }

        if (const auto second = secondTowerOf(amenity))
        {
            add(StreetObjectShape::PlayFrame,
                second->tower,
                World::halfTurn,
                railingPaint);
            add(StreetObjectShape::SecondPlayDeck, second->tower, 0.f, paint);
            add(StreetObjectShape::PlayBridge, second->bridge, 0.f, paint);
        }

        if (const auto swings = swingsOf(amenity))
        {
            add(StreetObjectShape::Swings, *swings, 0.f, paint);
            standOnFeet(objects.back(),
                        {Render::swingFeetAlongX, Render::swingFeetAlongZ},
                        terrain);
        }

        if (climbing)
        {
            add(StreetObjectShape::ClimbingWall, climbing->frame, 0.f, railingPaint);
            add(StreetObjectShape::BackClimbingWall,
                climbing->frame,
                World::halfTurn,
                paint);
            add(StreetObjectShape::MonkeyBars, climbing->monkeyBars, 0.f, paint);
        }

        for (const auto& bench: playgroundBenchesOf(amenity))
        {
            add(StreetObjectShape::ParkBench,
                bench,
                World::halfTurn,
                benchPaintOf(amenity));
            standOnFeet(objects.back(), benchFeet, terrain);
        }
    }

    if (amenity.kind == AmenityKind::Bench)
    {
        // On soil, and its record's back is towards minus z.
        add(StreetObjectShape::ParkBench,
            {},
            World::halfTurn,
            benchPaintOf(amenity));
        objects.back().foot.y -= courtLevel;
        standOnFeet(objects.back(), benchFeet, terrain);
    }

    return objects;
}

eacp::Vector<SolidBlock> solidBlocksOf(const Amenity& amenity)
{
    constexpr auto thin = 0.1f;
    auto blocks = eacp::Vector<SolidBlock> {};

    for (const auto& fence: fencesOf(amenity))
        blocks.add({0.f, fence.z, fence.width, thin});

    if (amenity.kind == AmenityKind::BasketballCourt
        || amenity.kind == AmenityKind::HalfBasketballCourt)
    {
        const auto court = BasketballLines {amenity};
        blocks.add({0.f, court.pole, 0.226f, 0.226f});

        if (!court.isHalf)
            blocks.add({0.f, -court.pole, 0.226f, 0.226f});
    }

    if (amenity.kind == AmenityKind::TennisCourt
        || amenity.kind == AmenityKind::VolleyballCourt)
        blocks.add({0.f, 0.f, amenity.width, thin});

    if (amenity.kind == AmenityKind::Bench)
        blocks.add({0.f, 0.f, amenity.width, amenity.depth});

    if (amenity.kind == AmenityKind::HockeyRink)
    {
        const auto rink = HockeyRink {amenity};

        for (auto end: courtEnds)
            blocks.add({0.f,
                        end * (rink.length + rink.goalDepth) * 0.5f,
                        HockeyRink::goalWidth,
                        rink.goalDepth});
    }

    if (amenity.kind == AmenityKind::SoccerField)
    {
        const auto field = PlayingField {amenity};

        for (auto end: courtEnds)
            for (auto side: courtEnds)
                blocks.add({side * field.goalWidth * 0.5f,
                            end * field.length * 0.5f,
                            goalThickness,
                            goalThickness});
    }

    if (amenity.kind == AmenityKind::HandballCourt)
        blocks.add({0.f, handballWallOf(amenity), amenity.width, handballWallDepth});

    if (amenity.kind == AmenityKind::Playground)
    {
        constexpr auto tower = 1.56f;
        constexpr auto slideLength = Render::slideEnd - 0.5f * tower;
        const auto [x, z] = playTowerOf(amenity);

        blocks.add({x, z, tower, tower});
        blocks.add({x, z + Render::slideEnd - 0.5f * slideLength, 1.f, slideLength});

        // The bridge is too low to walk under.
        if (const auto second = secondTowerOf(amenity))
        {
            blocks.add({second->tower.x, second->tower.z, tower, tower});
            blocks.add({second->bridge.x,
                        second->bridge.z,
                        Render::playBridgeLength,
                        Render::playBridgeWidth});
        }

        if (const auto swings = swingsOf(amenity))
        {
            constexpr auto seats =
                2.f * Render::swingSeatAlongX + Render::swingSeatWidth;
            blocks.add({swings->x, swings->z, seats, 0.28f});

            for (auto side: courtEnds)
                blocks.add({swings->x + side * Render::swingFeetAlongX,
                            swings->z,
                            thin,
                            2.f * Render::swingFeetAlongZ + thin});
        }

        if (const auto climbing = climbingPlaceOf(amenity))
        {
            constexpr auto post = 2.f * Render::monkeyPostRadius;
            const auto [frameX, frameZ] = climbing->frame;
            const auto [barsX, barsZ] = climbing->monkeyBars;

            blocks.add({frameX,
                        frameZ,
                        2.f * Render::climbingFeetAlongX + thin,
                        2.f * Render::climbingFeetAlongZ + thin});

            for (auto side: courtEnds)
                for (auto end: courtEnds)
                    blocks.add({barsX + side * Render::monkeyPostsAlongX,
                                barsZ + end * Render::monkeyPostsAlongZ,
                                post,
                                post});
        }

        for (const auto& bench: playgroundBenchesOf(amenity))
            blocks.add({bench.x, bench.z, 1.98f, 0.51f});
    }

    return blocks;
}
} // namespace blendiny::City
