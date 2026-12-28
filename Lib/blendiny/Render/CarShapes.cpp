#include "CarShapes.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <numbers>

namespace blendiny::Render
{
using Traffic::VehicleShell;
using Traffic::VehicleSize;

namespace
{
constexpr auto tyreColour = 0x141516u;
constexpr auto wheelArchColour = 0x0c0d0eu;
constexpr auto spokeColour = 0xa4a8acu;
constexpr auto spokeGapColour = 0x3c3f42u;
constexpr auto underbodyColour = 0x16181bu;
constexpr auto bumperColour = 0x26282bu;
constexpr auto grilleColour = 0x1c1e20u;
constexpr auto numberPlateColour = 0xb8babbu;
constexpr auto glassColour = 0x364754u;
constexpr auto headLampColour = 0xced9ddu;
constexpr auto tailLampColour = 0x8a1512u;
constexpr auto indicatorColour = 0xa8691cu;
constexpr auto taxiSignColour = 0xf5f1e1u;
constexpr auto stripeColour = 0x18191au;
constexpr auto closedDoorColour = 0xa2a5a6u;
constexpr auto openDoorColour = 0x0e0f10u;

enum class LoadSpace
{
    None,
    Closed,
    Open
};

enum class BackWindow
{
    None,
    Glazed
};

enum class SideStripes
{
    None,
    Painted
};

// Heights are shares of the vehicle's height, and z shares of its length with
// the front bumper at -0.5.
struct Profile
{
    float noseHeight = 0.f;
    float cowlHeight = 0.f;
    float tailHeight = 0.f;

    float cowlZ = 0.f;
    float roofFrontZ = 0.f;
    float roofRearZ = 0.f;
    float cabinRearZ = 0.f;

    int sideWindows = 3;

    // The share of the cabin's length with windows, and of its height.
    float glazedLength = 0.96f;
    float glazedHeight = 0.93f;

    float roofHeight = 1.f;

    // A share of the vehicle's width.
    float roofHalfWidth = 0.39f;

    BackWindow backWindow = BackWindow::Glazed;
    LoadSpace loadSpace = LoadSpace::None;
    SideStripes stripes = SideStripes::None;
};

constexpr auto mostSideWindows = 7;

constexpr Profile boxTruck(LoadSpace loadSpace)
{
    return {.noseHeight = 0.28f,
            .cowlHeight = 0.36f,
            .tailHeight = 0.235f,
            .cowlZ = -0.425f,
            .roofFrontZ = -0.27f,
            .roofRearZ = -0.175f,
            .cabinRearZ = -0.165f,
            .sideWindows = 1,
            .glazedLength = 0.85f,
            .glazedHeight = 0.85f,
            .roofHeight = 0.745f,
            .roofHalfWidth = 0.42f,
            .backWindow = BackWindow::None,
            .loadSpace = loadSpace};
}

constexpr Profile profileOf(VehicleShell shell)
{
    switch (shell)
    {
        case VehicleShell::LargeSuv:
            return {0.55f, 0.61f, 0.62f, -0.23f, -0.12f, 0.43f, 0.48f};
        case VehicleShell::Saloon:
            return {0.5f, 0.62f, 0.65f, -0.21f, -0.06f, 0.18f, 0.35f, 2};
        case VehicleShell::Hatchback:
            return {0.5f, 0.62f, 0.64f, -0.26f, -0.11f, 0.32f, 0.46f, 2};
        case VehicleShell::Estate:
            return {0.48f, 0.6f, 0.61f, -0.22f, -0.07f, 0.38f, 0.475f};
        case VehicleShell::TaxiSuv:
            return {0.54f, 0.61f, 0.62f, -0.24f, -0.1f, 0.37f, 0.468f};
        case VehicleShell::Van:
            return {.noseHeight = 0.38f,
                    .cowlHeight = 0.48f,
                    .tailHeight = 0.48f,
                    .cowlZ = -0.37f,
                    .roofFrontZ = -0.22f,
                    .roofRearZ = 0.485f,
                    .cabinRearZ = 0.495f,
                    .sideWindows = 1,
                    .glazedLength = 0.23f,
                    .glazedHeight = 0.72f,
                    .roofHalfWidth = 0.43f};
        case VehicleShell::BoxTruck:
            return boxTruck(LoadSpace::Closed);
        case VehicleShell::SportsSaloon:
            return {0.46f, 0.6f, 0.67f, -0.15f, 0.01f, 0.17f, 0.4f, 2};
        case VehicleShell::CompactSuv:
            return {0.54f, 0.61f, 0.64f, -0.23f, -0.09f, 0.31f, 0.46f, 2};
        case VehicleShell::ElectricSaloon:
            return {0.44f, 0.6f, 0.67f, -0.26f, -0.05f, 0.13f, 0.43f, 2};
        case VehicleShell::PeopleCarrier:
            return {0.49f, 0.57f, 0.58f, -0.31f, -0.13f, 0.44f, 0.487f};
        case VehicleShell::ElectricCrossover:
            return {0.46f, 0.59f, 0.67f, -0.27f, -0.06f, 0.2f, 0.462f, 2};
        case VehicleShell::ParcelTruck:
            return {.noseHeight = 0.34f,
                    .cowlHeight = 0.42f,
                    .tailHeight = 0.42f,
                    .cowlZ = -0.425f,
                    .roofFrontZ = -0.37f,
                    .roofRearZ = 0.49f,
                    .cabinRearZ = 0.495f,
                    .sideWindows = 1,
                    .glazedLength = 0.13f,
                    .glazedHeight = 0.68f,
                    .roofHalfWidth = 0.45f,
                    .backWindow = BackWindow::None};
        case VehicleShell::LoadingTruck:
            return boxTruck(LoadSpace::Open);
        case VehicleShell::SchoolBus:
            return {.noseHeight = 0.4f,
                    .cowlHeight = 0.47f,
                    .tailHeight = 0.5f,
                    .cowlZ = -0.33f,
                    .roofFrontZ = -0.29f,
                    .roofRearZ = 0.482f,
                    .cabinRearZ = 0.495f,
                    .sideWindows = mostSideWindows,
                    .glazedHeight = 0.7f,
                    .roofHalfWidth = 0.44f,
                    .stripes = SideStripes::Painted};
        case VehicleShell::HybridSaloon:
            return {0.48f, 0.61f, 0.68f, -0.24f, -0.03f, 0.1f, 0.42f, 2};
    }

    return {};
}

struct Finish
{
    CarPart part = CarPart::Paint;
    std::uint32_t colour = 0xffffffu;
};

constexpr auto paint = Finish {};
constexpr auto glass = Finish {CarPart::Glass, glassColour};

constexpr Finish trim(std::uint32_t colour)
{
    return {CarPart::Trim, colour};
}

// Of a Face, from its left (or front) edge and from its lower edge.
struct Share
{
    float from = 0.f;
    float to = 1.f;
};

struct Face
{
    Vec3 at(float along, float up) const
    {
        const auto lower = lowerStart + (lowerEnd - lowerStart) * along;
        const auto upper = upperStart + (upperEnd - upperStart) * along;
        return lower + (upper - lower) * up;
    }

    Vec3 lowerStart;
    Vec3 lowerEnd;
    Vec3 upperStart;
    Vec3 upperEnd;
};

// One cut across the lower body: its middle line, and its half widths.
struct Station
{
    float z = 0.f;
    float deckHeight = 0.f;
    float width = 1.f;
};

class ShapeBuilder
{
public:
    ShapeBuilder(CarShapes& target, VehicleShell shellToBuild)
        : shapes(target)
        , shell(shellToBuild)
        , size(Traffic::sizeOf(shellToBuild))
        , profile(profileOf(shellToBuild))
        , sillHeight(size.wheelRadius * 0.62f)
        , waistHeight(std::lerp(
              sillHeight, (profile.noseHeight - noseDrop) * size.height, 0.7f))
        , firstVertex(target.vertices.size())
    {
    }

    void build()
    {
        addUnderbody();
        addLowerBody();
        addCabin();
        addLoadSpace();
        addTaxiSign();
        addWheels();
    }

private:
    static constexpr auto noseDrop = 0.04f;
    static constexpr auto panelGap = 0.012f;

    Vec3 placed(float widthShare, float height, float lengthShare) const
    {
        return {widthShare * size.width, height, lengthShare * size.length};
    }

    std::uint32_t addVertex(const Vec3& position,
                            const Vec3& normal,
                            const Finish& finish,
                            const Vec3& axle = {})
    {
        const auto index = (std::uint32_t) (shapes.vertices.size() - firstVertex);
        const auto colour = Color::fromRGB(finish.colour);

        shapes.vertices.add(
            {position,
             packedNormal(normal),
             eacp::GPU::UNorm8x4::fromFloats(colour.r, colour.g, colour.b, 1.f),
             finish.part,
             axle});

        return index;
    }

    void addTriangle(std::uint32_t a, std::uint32_t b, std::uint32_t c)
    {
        if (firstVertex == 0)
            shapes.indices.add({a, b, c});
    }

    // Faces away from `inside`.
    void addQuad(const Face& face, const Vec3& inside, const Finish& finish)
    {
        auto corners = std::array {
            face.lowerStart, face.lowerEnd, face.upperEnd, face.upperStart};

        auto normal = cross(corners[2] - corners[0], corners[3] - corners[1]);

        if (dot(normal, face.at(0.5f, 0.5f) - inside) < 0.f)
        {
            std::swap(corners[1], corners[3]);
            normal = normal * -1.f;
        }

        const auto area = length(normal);
        const auto unitNormal =
            area > 0.f ? normal * (1.f / area) : Vec3 {0.f, 1.f, 0.f};

        const auto a = addVertex(corners[0], unitNormal, finish);
        const auto b = addVertex(corners[1], unitNormal, finish);
        const auto c = addVertex(corners[2], unitNormal, finish);
        const auto d = addVertex(corners[3], unitNormal, finish);

        addTriangle(a, b, c);
        addTriangle(a, c, d);
    }

    // A piece this shell doesn't have, in the place it takes in the others.
    void addNoQuad() { addQuad({}, {}, {}); }

    // A part of `face`, just in front of it.
    void addPanel(const Face& face,
                  Share along,
                  Share up,
                  const Vec3& inside,
                  const Finish& finish)
    {
        auto normal = normalize(
            cross(face.upperEnd - face.lowerStart, face.upperStart - face.lowerEnd));

        if (dot(normal, face.at(0.5f, 0.5f) - inside) < 0.f)
            normal = normal * -1.f;

        const auto forward = normal * panelGap;

        addQuad({face.at(along.from, up.from) + forward,
                 face.at(along.to, up.from) + forward,
                 face.at(along.from, up.to) + forward,
                 face.at(along.to, up.to) + forward},
                inside,
                finish);
    }

    void addUnderbody()
    {
        constexpr auto halfWidth = 0.42f;
        constexpr auto halfLength = 0.44f;
        const auto lowest = size.wheelRadius * 0.35f;
        const auto highest = sillHeight + 0.03f;
        const auto inside = Vec3 {0.f, lowest, 0.f};

        for (auto side: {-1.f, 1.f})
        {
            const auto x = side * halfWidth;
            const auto z = side * halfLength;

            addQuad({placed(x, lowest, -halfLength),
                     placed(x, lowest, halfLength),
                     placed(x, highest, -halfLength),
                     placed(x, highest, halfLength)},
                    inside,
                    trim(underbodyColour));

            addQuad({placed(-halfWidth, lowest, z),
                     placed(halfWidth, lowest, z),
                     placed(-halfWidth, highest, z),
                     placed(halfWidth, highest, z)},
                    inside,
                    trim(underbodyColour));
        }
    }

    Vec3 sillAt(const Station& station, float side) const
    {
        return placed(side * 0.47f * station.width, sillHeight, station.z * 0.98f);
    }

    Vec3 waistAt(const Station& station, float side) const
    {
        return placed(side * 0.498f * station.width, waistHeight, station.z);
    }

    Vec3 deckAt(const Station& station, float side) const
    {
        return placed(side * 0.47f * station.width,
                      station.deckHeight * size.height,
                      station.z * 0.985f);
    }

    std::array<Station, 6> stations() const
    {
        constexpr auto squareTailFrom = 0.44f;
        const auto isSquare = profile.cabinRearZ > squareTailFrom
                              || profile.loadSpace != LoadSpace::None;

        return {{{-0.5f, profile.noseHeight - noseDrop, 0.86f},
                 {-0.455f, profile.noseHeight, 0.965f},
                 {profile.cowlZ, profile.cowlHeight, 1.f},
                 {std::min(profile.cabinRearZ, 0.43f), profile.tailHeight, 1.f},
                 {0.465f, profile.tailHeight, isSquare ? 0.99f : 0.965f},
                 {0.5f, profile.tailHeight - 0.02f, isSquare ? 0.96f : 0.87f}}};
    }

    void addLowerBody()
    {
        const auto cuts = stations();

        for (auto index = 0; index + 1 < (int) cuts.size(); ++index)
        {
            const auto& front = cuts[(std::size_t) index];
            const auto& rear = cuts[(std::size_t) index + 1];
            const auto inside = placed(0.f, sillHeight, 0.5f * (front.z + rear.z));

            for (auto side: {-1.f, 1.f})
            {
                addQuad({sillAt(front, side),
                         sillAt(rear, side),
                         waistAt(front, side),
                         waistAt(rear, side)},
                        inside,
                        paint);
                addQuad({waistAt(front, side),
                         waistAt(rear, side),
                         deckAt(front, side),
                         deckAt(rear, side)},
                        inside,
                        paint);
            }

            addQuad({deckAt(front, -1.f),
                     deckAt(front, 1.f),
                     deckAt(rear, -1.f),
                     deckAt(rear, 1.f)},
                    inside,
                    paint);
        }

        addFront(cuts.front());
        addRear(cuts.back());
        addStripes(cuts[2], cuts[4]);
    }

    Face lowerEnd(const Station& station) const
    {
        return {sillAt(station, -1.f),
                sillAt(station, 1.f),
                waistAt(station, -1.f),
                waistAt(station, 1.f)};
    }

    Face upperEnd(const Station& station) const
    {
        return {waistAt(station, -1.f),
                waistAt(station, 1.f),
                deckAt(station, -1.f),
                deckAt(station, 1.f)};
    }

    void addFront(const Station& station)
    {
        const auto inside = placed(0.f, waistHeight, 0.f);
        const auto lower = lowerEnd(station);
        const auto upper = upperEnd(station);

        addQuad(lower, inside, paint);
        addQuad(upper, inside, paint);

        addPanel(lower, {0.12f, 0.88f}, {0.1f, 0.75f}, inside, trim(bumperColour));
        addPanel(upper, {0.32f, 0.68f}, {0.15f, 0.85f}, inside, trim(grilleColour));

        const auto lamp = Finish {CarPart::HeadLamp, headLampColour};
        addPanel(upper, {0.08f, 0.28f}, {0.25f, 0.9f}, inside, lamp);
        addPanel(upper, {0.72f, 0.92f}, {0.25f, 0.9f}, inside, lamp);

        addIndicators(upper, 0.01f, 0.07f, {0.25f, 0.9f}, inside);
    }

    void addRear(const Station& station)
    {
        const auto inside = placed(0.f, waistHeight, 0.f);
        const auto lower = lowerEnd(station);
        const auto upper = upperEnd(station);

        addQuad(lower, inside, paint);
        addQuad(upper, inside, paint);

        addPanel(lower, {0.08f, 0.92f}, {0.05f, 0.7f}, inside, trim(bumperColour));
        addPanel(
            upper, {0.4f, 0.6f}, {0.2f, 0.55f}, inside, trim(numberPlateColour));

        const auto lamp = Finish {CarPart::TailLamp, tailLampColour};
        addPanel(upper, {0.02f, 0.23f}, {0.52f, 0.92f}, inside, lamp);
        addPanel(upper, {0.77f, 0.98f}, {0.52f, 0.92f}, inside, lamp);

        addIndicators(upper, 0.02f, 0.23f, {0.32f, 0.5f}, inside);
    }

    // `outer` and `inner` count from the left edge, and mirrored from the right.
    void addIndicators(
        const Face& face, float outer, float inner, Share up, const Vec3& inside)
    {
        addPanel(face,
                 {outer, inner},
                 up,
                 inside,
                 {CarPart::LeftIndicator, indicatorColour});
        addPanel(face,
                 {1.f - inner, 1.f - outer},
                 up,
                 inside,
                 {CarPart::RightIndicator, indicatorColour});
    }

    void addStripes(const Station& front, const Station& rear)
    {
        const auto inside = placed(0.f, waistHeight, 0.f);

        for (auto side: {-1.f, 1.f})
        {
            const auto face = Face {waistAt(front, side),
                                    waistAt(rear, side),
                                    deckAt(front, side),
                                    deckAt(rear, side)};

            for (auto lowest: {0.2f, 0.62f})
            {
                if (profile.stripes == SideStripes::Painted)
                    addPanel(face,
                             {0.f, 1.f},
                             {lowest, lowest + 0.17f},
                             inside,
                             trim(stripeColour));
                else
                    addNoQuad();
            }
        }
    }

    struct Ring
    {
        Vec3 corner(float side, bool isFront) const
        {
            const auto& middle = isFront ? front : rear;
            return {side * halfWidth, middle.y, middle.z};
        }

        Face sideFace(const Ring& above, float side) const
        {
            return {corner(side, true),
                    corner(side, false),
                    above.corner(side, true),
                    above.corner(side, false)};
        }

        Face endFace(const Ring& above, bool isFront) const
        {
            return {corner(-1.f, isFront),
                    corner(1.f, isFront),
                    above.corner(-1.f, isFront),
                    above.corner(1.f, isFront)};
        }

        Face lid() const
        {
            return {corner(-1.f, true),
                    corner(1.f, true),
                    corner(-1.f, false),
                    corner(1.f, false)};
        }

        float halfWidth = 0.f;
        Vec3 front;
        Vec3 rear;
    };

    void addBand(const Ring& lower,
                 const Ring& upper,
                 const Vec3& inside,
                 const Finish& finish)
    {
        for (auto side: {-1.f, 1.f})
        {
            addQuad(lower.sideFace(upper, side), inside, finish);
            addQuad(lower.endFace(upper, side < 0.f), inside, finish);
        }
    }

    void addCabin()
    {
        constexpr auto hiddenInBody = 0.02f;
        constexpr auto roofEdge = 0.035f;
        constexpr auto baseHalfWidth = 0.455f;

        const auto roof = profile.roofHeight * size.height;
        const auto roofRim = roof - roofEdge * size.height;

        const auto base =
            Ring {baseHalfWidth * size.width,
                  placed(0.f,
                         (profile.cowlHeight - hiddenInBody) * size.height,
                         profile.cowlZ),
                  placed(0.f,
                         (profile.tailHeight - hiddenInBody) * size.height,
                         profile.cabinRearZ)};

        const auto rim = Ring {profile.roofHalfWidth * size.width,
                               placed(0.f, roofRim, profile.roofFrontZ),
                               placed(0.f, roofRim, profile.roofRearZ)};

        const auto top = Ring {
            rim.halfWidth - 0.09f,
            Vec3 {0.f, roof, rim.front.z + 0.12f},
            Vec3 {0.f, roof, std::max(rim.rear.z - 0.12f, rim.front.z + 0.2f)}};

        const auto inside =
            placed(0.f, 0.8f * roof, 0.5f * (profile.cowlZ + profile.cabinRearZ));
        addBand(base, rim, inside, paint);
        addBand(rim, top, inside, paint);
        addQuad(top.lid(), inside, paint);

        addPanel(
            base.endFace(rim, true), {0.04f, 0.96f}, {0.1f, 0.95f}, inside, glass);

        if (profile.backWindow == BackWindow::Glazed)
            addPanel(base.endFace(rim, false),
                     {0.08f, 0.92f},
                     {0.18f, profile.glazedHeight},
                     inside,
                     glass);
        else
            addNoQuad();

        for (auto side: {-1.f, 1.f})
            addSideWindows(base.sideFace(rim, side), inside);
    }

    void addSideWindows(const Face& face, const Vec3& inside)
    {
        constexpr auto firstAlong = 0.035f;
        const auto pillar =
            0.09f / (size.length * (profile.cabinRearZ - profile.cowlZ));
        const auto pitch =
            (profile.glazedLength - firstAlong) / (float) profile.sideWindows;

        for (auto window = 0; window < mostSideWindows; ++window)
        {
            const auto start = firstAlong + pitch * (float) window;

            if (window < profile.sideWindows)
                addPanel(face,
                         {start, start + pitch - pillar},
                         {0.14f, profile.glazedHeight},
                         inside,
                         glass);
            else
                addNoQuad();
        }
    }

    void addLoadSpace()
    {
        if (profile.loadSpace == LoadSpace::None)
        {
            constexpr auto piecesOfOne = 6;

            for (auto piece = 0; piece < piecesOfOne; ++piece)
                addNoQuad();

            return;
        }

        constexpr auto halfWidth = 0.495f;
        constexpr auto frontZ = -0.161f;
        constexpr auto rearZ = 0.498f;
        const auto floor = (profile.tailHeight - 0.005f) * size.height;

        const auto ringAt = [&](float height)
        {
            return Ring {halfWidth * size.width,
                         placed(0.f, height, frontZ),
                         placed(0.f, height, rearZ)};
        };

        const auto bottom = ringAt(floor);
        const auto top = ringAt(size.height);
        const auto inside = placed(0.f, 0.5f * size.height, 0.1f);
        const auto isOpen = profile.loadSpace == LoadSpace::Open;

        addBand(bottom, top, inside, paint);
        addQuad(top.lid(), inside, paint);
        addPanel(bottom.endFace(top, false),
                 {0.05f, 0.95f},
                 {0.03f, 0.94f},
                 inside,
                 trim(isOpen ? openDoorColour : closedDoorColour));
    }

    void addTaxiSign()
    {
        constexpr auto halfWidth = 0.42f;
        constexpr auto halfDepth = 0.13f;
        constexpr auto signHeight = 0.19f;
        const auto roof = profile.roofHeight * size.height;
        const auto z = 0.5f * (profile.roofFrontZ + profile.roofRearZ) * size.length;

        const auto ringAt = [&](float height, float inset)
        {
            return Ring {halfWidth - inset,
                         {0.f, height, z - halfDepth + inset},
                         {0.f, height, z + halfDepth - inset}};
        };

        const auto finish = Finish {CarPart::TaxiSign, taxiSignColour};
        const auto inside = Vec3 {0.f, roof, z};
        const auto top = ringAt(roof + signHeight, 0.03f);

        addBand(ringAt(roof - 0.02f, 0.f), top, inside, finish);
        addQuad(top.lid(), inside, finish);
    }

    void addWheels()
    {
        const auto axles = axlesOf(shell);

        for (auto side: {-1.f, 1.f})
            for (auto z: {axles.frontZ, axles.rearZ})
                addWheel(side, {0.f, size.wheelRadius, z});
    }

    static Vec3 aroundAxle(const Vec3& axle, float x, float radius, float angle)
    {
        return {
            x, axle.y + radius * std::cos(angle), axle.z + radius * std::sin(angle)};
    }

    // Counter-clockwise on the left; mirrored on the right.
    void addTriangleOnSide(float side,
                           std::uint32_t a,
                           std::uint32_t b,
                           std::uint32_t c)
    {
        if (side < 0.f)
            addTriangle(a, b, c);
        else
            addTriangle(a, c, b);
    }

    void addWheel(float side, const Vec3& axle)
    {
        constexpr auto tyreProud = 0.012f;
        constexpr auto hubProud = 0.018f;
        constexpr auto hubShare = 0.66f;
        const auto halfWidth = 0.5f * size.width;

        addWheelArch(side, axle, side * (halfWidth + 0.004f));
        addTyre(side, axle, side * (halfWidth + tyreProud));
        addHub(
            side, axle, side * (halfWidth + hubProud), hubShare * size.wheelRadius);
    }

    void addWheelArch(float side, const Vec3& axle, float x)
    {
        constexpr auto segments = 8;
        const auto radius = 1.14f * size.wheelRadius;
        const auto lowest = 0.7f * size.wheelRadius;
        const auto outwards = Vec3 {side, 0.f, 0.f};
        const auto finish = trim(wheelArchColour);

        const auto centre = addVertex({x, axle.y, axle.z}, outwards, finish);

        for (auto index = 0; index <= segments; ++index)
        {
            const auto angle =
                std::numbers::pi_v<float> * 1.2f * ((float) index / segments - 0.5f);
            auto point = aroundAxle(axle, x, radius, angle);
            point.y = std::max(point.y, lowest);

            const auto vertex = addVertex(point, outwards, finish);

            if (index > 0)
                addTriangleOnSide(side, centre, vertex, vertex - 1);
        }
    }

    void addTyre(float side, const Vec3& axle, float outerX)
    {
        constexpr auto segments = 14;
        constexpr auto tyreWidth = 0.22f;
        const auto innerX = outerX - side * tyreWidth;
        const auto outwards = Vec3 {side, 0.f, 0.f};
        const auto finish = Finish {CarPart::Wheel, tyreColour};

        const auto centre =
            addVertex({outerX, axle.y, axle.z}, outwards, finish, axle);

        const auto angleOf = [](int index)
        {
            return 2.f * std::numbers::pi_v<float>
                   * (float) index / (float) segments;
        };

        for (auto index = 0; index <= segments; ++index)
        {
            const auto angle = angleOf(index);
            const auto fromAxle = Vec3 {0.f, std::cos(angle), std::sin(angle)};
            const auto point = aroundAxle(axle, outerX, size.wheelRadius, angle);
            const auto hidden = aroundAxle(axle, innerX, size.wheelRadius, angle);

            const auto face = addVertex(point, outwards, finish, axle);
            const auto outer = addVertex(point, fromAxle, finish, axle);
            const auto inner = addVertex(hidden, fromAxle, finish, axle);

            if (index == 0)
                continue;

            addTriangleOnSide(side, centre, face, face - 3);
            addTriangleOnSide(side, outer - 3, outer, inner);
            addTriangleOnSide(side, outer - 3, inner, inner - 3);
        }
    }

    void addHub(float side, const Vec3& axle, float x, float radius)
    {
        constexpr auto segments = 10;
        const auto outwards = Vec3 {side, 0.f, 0.f};

        const auto angleOf = [](int index)
        {
            return 2.f * std::numbers::pi_v<float>
                   * (float) index / (float) segments;
        };

        for (auto index = 0; index < segments; ++index)
        {
            const auto isSpoke = index % 2 == 0;
            const auto finish =
                Finish {CarPart::Wheel, isSpoke ? spokeColour : spokeGapColour};

            const auto centre =
                addVertex({x, axle.y, axle.z}, outwards, finish, axle);
            const auto start = addVertex(
                aroundAxle(axle, x, radius, angleOf(index)), outwards, finish, axle);
            const auto end =
                addVertex(aroundAxle(axle, x, radius, angleOf(index + 1)),
                          outwards,
                          finish,
                          axle);

            addTriangleOnSide(side, centre, end, start);
        }
    }

    CarShapes& shapes;
    VehicleShell shell;
    VehicleSize size;
    Profile profile;

    // Metres.
    float sillHeight;
    float waistHeight;

    int firstVertex;
};
} // namespace

CarAxles axlesOf(VehicleShell shell)
{
    constexpr auto truckFrontOverhang = 0.88f;
    constexpr auto truckRearOverhang = 1.18f;
    constexpr auto busRearOverhang = 2.11f;
    const auto halfLength = 0.5f * Traffic::sizeOf(shell).length;

    switch (shell)
    {
        case VehicleShell::Van:
        case VehicleShell::BoxTruck:
        case VehicleShell::ParcelTruck:
        case VehicleShell::LoadingTruck:
            return {truckFrontOverhang - halfLength, halfLength - truckRearOverhang};
        case VehicleShell::SchoolBus:
            return {truckFrontOverhang - halfLength, halfLength - busRearOverhang};
        case VehicleShell::LargeSuv:
        case VehicleShell::TaxiSuv:
        case VehicleShell::CompactSuv:
        case VehicleShell::PeopleCarrier:
        case VehicleShell::ElectricCrossover:
            return {-0.628f * halfLength, 0.591f * halfLength};
        case VehicleShell::Hatchback:
            return {-0.641f * halfLength, 0.664f * halfLength};
        default:
            return {-0.598f * halfLength, 0.591f * halfLength};
    }
}

std::span<const CarVertex> CarShapes::verticesOf(VehicleShell shell) const
{
    return std::span {vertices.data(), (std::size_t) vertices.size()}.subspan(
        (std::size_t) ((int) shell * verticesPerShell),
        (std::size_t) verticesPerShell);
}

CarShapes makeCarShapes()
{
    auto shapes = CarShapes {};

    for (auto shell = 0; shell < Traffic::numVehicleShells; ++shell)
    {
        ShapeBuilder {shapes, (VehicleShell) shell}.build();

        if (shell == 0)
            shapes.verticesPerShell = shapes.vertices.size();

        assert(shapes.vertices.size() == (shell + 1) * shapes.verticesPerShell);
    }

    return shapes;
}
} // namespace blendiny::Render
