#include "StreetObjectShapes.h"

#include "ShapeSurfaces.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace blendiny::Render
{
namespace
{
constexpr auto slate = 0x3c4546u;
constexpr auto steel = 0xb6b7b0u;
constexpr auto chrome = 0xd1d3c8u;
constexpr auto darkPaint = 0x202926u;
constexpr auto soot = 0x161e1fu;

// Hides the gap under what stands on sloping ground.
constexpr auto belowGround = -0.045f;

// The same for what is too large for that and stays level.
constexpr auto plinthBottom = -0.3f;

constexpr auto facings = std::array {-1.f, 1.f};

struct LampDesign
{
    float poleTop = 0.f;
    bool hasCurvedArm = false;
};

struct BasketDesign
{
    std::uint32_t wall = 0;
    std::uint32_t rim = 0;
    std::uint32_t band = 0;
    bool isWire = false;
    bool hasHandle = false;
};

struct BenchDesign
{
    float seatLength = 2.286f;
    bool hasBack = false;

    // With tinted slats, and armrests at its ends only.
    bool isWooden = false;
};

class StreetObjectBuilder final : ShapeSurfaces
{
public:
    StreetObjectShapes build()
    {
        for (auto index = 0; index < numStreetObjectShapes; ++index)
        {
            part = &shapes.parts[(std::size_t) index];
            part->firstIndex = shapes.indices.size();
            addShape((StreetObjectShape) index);
            part->indexCount = shapes.indices.size() - part->firstIndex;
        }

        return std::move(shapes);
    }

private:
    std::uint32_t addVertex(const Vec3& position, const Vec3& normal) override
    {
        const auto srgb = Color::fromRGB(colour);

        shapes.vertices.add({position,
                             packedNormal(normal),
                             eacp::GPU::UNorm8x4::fromFloats(
                                 srgb.r, srgb.g, srgb.b, isTinted ? 1.f : 0.f)});
        part->bounds.include(position);

        return (std::uint32_t) shapes.vertices.size() - 1;
    }

    void addTriangle(std::uint32_t a, std::uint32_t b, std::uint32_t c) override
    {
        shapes.indices.add({a, b, c});
    }

    void paint(std::uint32_t newColour)
    {
        colour = newColour;
        isTinted = false;
    }

    void useTint() { isTinted = true; }

    void addShape(StreetObjectShape shape)
    {
        switch (shape)
        {
            case StreetObjectShape::Hydrant:
                return addHydrant();
            case StreetObjectShape::RingRack:
                return addRingRack();
            case StreetObjectShape::HoopRack:
                return addHoopRack();
            case StreetObjectShape::Lamp:
                return addLamp({.poleTop = 7.49f});
            case StreetObjectShape::TallLamp:
                return addLamp({.poleTop = 8.31f});
            case StreetObjectShape::CurvedLamp:
                return addLamp({.poleTop = 8.534f, .hasCurvedArm = true});
            case StreetObjectShape::WireBin:
                return addBasket({.wall = 0x2c3d34,
                                  .rim = 0x345443,
                                  .band = darkPaint,
                                  .isWire = true});
            case StreetObjectShape::LinedBin:
                return addBasket({.wall = 0x60605c,
                                  .rim = 0x444a47,
                                  .band = 0x333936,
                                  .hasHandle = true});
            case StreetObjectShape::BlueRecyclingBin:
                return addRecyclingBin(0x117aba, true);
            case StreetObjectShape::GreenRecyclingBin:
                return addRecyclingBin(0x14834f, false);
            case StreetObjectShape::CompactorBin:
                return addCompactor();
            case StreetObjectShape::DarkRibbedBin:
                return addBasket(
                    {.wall = 0x343a36, .rim = 0x363838, .band = darkPaint});
            case StreetObjectShape::GreenRibbedBin:
                return addBasket(
                    {.wall = 0x343a36, .rim = 0x345443, .band = 0x285742});
            case StreetObjectShape::BacklessBench:
                return addBench({});
            case StreetObjectShape::BenchWithBack:
                return addBench({.hasBack = true});
            case StreetObjectShape::ParkBench:
                return addBench(
                    {.seatLength = 1.98f, .hasBack = true, .isWooden = true});
            case StreetObjectShape::PhoneKiosk:
                return addPhoneKiosk();
            case StreetObjectShape::BusShelter:
                return addBusShelter();
            case StreetObjectShape::SubwayStairs:
                return addSubwayStairs();
            case StreetObjectShape::Newsstand:
                return addNewsstand();
            case StreetObjectShape::SubwayElevator:
                return addSubwayElevator();
            case StreetObjectShape::BasketballHoop:
                return addBasketballHoop();
            case StreetObjectShape::PlayFrame:
                return addPlayFrame(playDeck);
            case StreetObjectShape::RoofedPlayFrame:
                addPlayFrame(playDeck);
                return addPlayRoof();
            case StreetObjectShape::LowPlayFrame:
                addPlayFrame(lowPlayDeck);
                return addPlayRoof();
            case StreetObjectShape::PlayDeck:
                addPlayDeck(playDeck, -1.f);
                return addSlide(playDeck);
            case StreetObjectShape::LowPlayDeck:
                addPlayDeck(lowPlayDeck, -1.f);
                return addSlide(lowPlayDeck);
            case StreetObjectShape::SecondPlayDeck:
                addPlayDeck(playDeck, 1.f);
                return addPlayRoof();
            case StreetObjectShape::PlayBridge:
                return addPlayBridge();
            case StreetObjectShape::Swings:
                return addSwings();
            case StreetObjectShape::ClimbingWall:
                return addClimbingWall(1.f);
            case StreetObjectShape::BackClimbingWall:
                return addClimbingWall(-1.f);
            case StreetObjectShape::MonkeyBars:
                return addMonkeyBars();
        }
    }

    // Closed at the top.
    void addCylinder(float middle, float height, float radius, int sides)
    {
        const auto bottom = middle - 0.5f * height;
        const auto top = middle + 0.5f * height;

        addTurned(std::array {ProfileRing {0.f, bottom},
                              ProfileRing {radius, bottom},
                              ProfileRing {radius, top},
                              ProfileRing {0.f, top}},
                  sides);
    }

    // Its larger outlet is towards plus z.
    void addHydrant()
    {
        useTint();
        addTurned(std::array {ProfileRing {0.171f, belowGround},
                              ProfileRing {0.18f, 0.129f},
                              ProfileRing {0.14f, 0.153f},
                              ProfileRing {0.138f, 0.589f},
                              ProfileRing {0.18f, 0.645f}},
                  10);

        addOutlet(0.095f, 1.f);
        addOutlet(0.069f, -1.f);

        paint(0x45433d);
        addCylinder(0.642f, 0.043f, 0.183f, 10);

        paint(0xcfcec6);
        addTurned(std::array {ProfileRing {0.181f, 0.664f},
                              ProfileRing {0.181f, 0.673f},
                              ProfileRing {0.144f, 0.743f},
                              ProfileRing {0.084f, 0.789f},
                              ProfileRing {0.055f, 0.8f},
                              ProfileRing {0.05f, 0.82f},
                              ProfileRing {0.f, 0.82f}},
                  12);

        paint(0x666865);
        addCylinder(0.835f, 0.05f, 0.042f, 5);
    }

    void addOutlet(float radius, float facing)
    {
        constexpr auto height = 0.422f;

        useTint();
        addTurned(std::array {ProfileRing {0.76f * radius, 0.1f},
                              ProfileRing {radius, 0.171f},
                              ProfileRing {0.87f * radius, 0.218f},
                              ProfileRing {0.f, 0.229f}},
                  8,
                  {0.f, height, 0.f},
                  {0.f, 0.f, facing});

        paint(0x64645b);
        addBox({0.f, height, 0.238f * facing},
               {0.53f * radius, 0.53f * radius, 0.046f});
    }

    // A flat band around a bar, on one post.
    void addRingRack()
    {
        constexpr auto middle = 0.425f;
        constexpr auto outside = 0.379f;
        constexpr auto inside = 0.347f;
        constexpr auto halfDepth = 0.035f;

        paint(0xc2c5c4);
        addTurned(std::array {ProfileRing {outside, -halfDepth},
                              ProfileRing {outside, halfDepth},
                              ProfileRing {inside, halfDepth},
                              ProfileRing {inside, -halfDepth},
                              ProfileRing {outside, -halfDepth}},
                  19,
                  {0.f, middle, 0.f},
                  {0.f, 0.f, 1.f});

        paint(chrome);
        addBox({0.f, middle, 0.f}, {0.71f, 0.058f, 0.032f});

        paint(steel);
        addBox({0.f, 0.072f, 0.f}, {0.134f, 0.061f, 0.091f});

        paint(0x838685);
        addBox({0.f, 0.005f, 0.f}, {0.221f, 0.094f, 0.164f});
    }

    void addHoopRack()
    {
        constexpr auto radius = 0.032f;
        constexpr auto sides = 6;

        for (auto side: facings)
        {
            paint(slate);
            addBox({0.398f * side, 0.005f, 0.f}, {0.123f, 0.097f, 0.142f});

            paint(steel);
            addRod({0.398f * side, 0.031f, 0.f},
                   {0.398f * side, 0.78f, 0.f},
                   radius,
                   sides);
            addRod({0.398f * side, 0.769f, 0.f},
                   {0.331f * side, 0.838f, 0.f},
                   radius,
                   sides);
        }

        addRod({-0.341f, 0.837f, 0.f}, {0.341f, 0.837f, 0.f}, radius, sides);
    }

    // The arm reaches towards plus z.
    void addLamp(const LampDesign& design)
    {
        const auto top = design.poleTop;

        useTint();
        addTurned(std::array {ProfileRing {0.18f, belowGround},
                              ProfileRing {0.174f, 0.399f},
                              ProfileRing {0.184f, 0.417f},
                              ProfileRing {0.183f, 0.465f},
                              ProfileRing {0.123f, 0.5f},
                              ProfileRing {0.122f, 2.14f},
                              ProfileRing {0.0695f, top},
                              ProfileRing {0.f, top}},
                  8);

        paint(0x767970);
        addCylinder(2.15f, 0.037f, 0.129f, 8);

        useTint();

        if (design.hasCurvedArm)
            addCurvedLampArm(top);
        else
            addStraightLampArm(top);

        addLampHead(top);
    }

    static constexpr auto armRise = 0.61f;
    static constexpr auto armEnd = 2.71f;

    void addStraightLampArm(float top)
    {
        const auto armHeight = top + armRise;

        addRod({0.f, top - 0.152f, 0.f}, {0.f, armHeight, 1.275f}, 0.061f, 6);
        addRod({0.f, armHeight, 1.24f}, {0.f, armHeight, armEnd}, 0.064f, 6);
        addRod({0.f, top - 0.539f, 0.f}, {0.f, top + 0.589f, 1.941f}, 0.044f, 6);

        paint(steel);
        addCylinder(top - 0.071f, 0.181f, 0.096f, 8);
    }

    void addCurvedLampArm(float top)
    {
        constexpr auto numRods = 5;

        const auto pointAt = [top](int index)
        {
            const auto angle =
                0.5f * std::numbers::pi_v<float> * (float) index / (float) numRods;
            return Vec3 {0.f,
                         top - 0.161f + 0.771f * std::sin(angle),
                         0.944f * (1.f - std::cos(angle))};
        };

        for (auto index = 0; index < numRods; ++index)
            addRod(pointAt(index), pointAt(index + 1), 0.071f, 6);

        const auto armHeight = top + armRise;
        addRod({0.f, armHeight, 0.911f}, {0.f, armHeight, armEnd}, 0.064f, 6);
    }

    void addLampHead(float top)
    {
        paint(slate);
        addBox({0.f, top + 0.583f, lampArmReach}, {0.405f, 0.125f, 0.756f});

        useTint();
        addBox({0.f, top + 0.669f, lampArmReach}, {0.34f, 0.08f, 0.68f});

        paint(chrome);
        addBox({0.f, top + 0.514f, 3.051f}, {0.38f, 0.039f, 0.447f});

        paint(0xe8e9d8);
        addBox({0.f, top + 0.49f, 3.059f}, {0.317f, 0.02f, 0.348f});
    }

    void addBasket(const BasketDesign& design)
    {
        constexpr auto sides = 12;
        const auto foot = design.isWire ? 0.243f : 0.288f;

        paint(darkPaint);
        addTurned(std::array {ProfileRing {foot, belowGround},
                              ProfileRing {foot, 0.09f},
                              ProfileRing {0.f, 0.09f}},
                  sides);

        paint(design.wall);
        addTurned(std::array {ProfileRing {design.isWire ? 0.242f : 0.279f, 0.059f},
                              ProfileRing {0.31f, 0.8695f}},
                  sides);

        paint(design.rim);

        if (design.isWire)
            addWireBasketTop();
        else
            addSolidBasketTop(design);

        addBasketWell(design.isWire ? 0.284f : 0.18f,
                      design.isWire ? 0.764f : 0.79f);
    }

    void addWireBasketTop()
    {
        addTurned(std::array {ProfileRing {0.31f, 0.858f},
                              ProfileRing {0.323f, 0.866f},
                              ProfileRing {0.321f, 0.89f},
                              ProfileRing {0.287f, 0.89f},
                              ProfileRing {0.284f, 0.764f}},
                  12);
        addBox({0.f, 0.774f, 0.294f}, {0.349f, 0.084f, 0.055f});
    }

    void addSolidBasketTop(const BasketDesign& design)
    {
        addTurned(std::array {ProfileRing {0.325f, 0.852f},
                              ProfileRing {0.33f, 0.919f},
                              ProfileRing {0.309f, 0.94f},
                              ProfileRing {0.198f, 0.94f},
                              ProfileRing {0.18f, 0.904f},
                              ProfileRing {0.18f, 0.79f}},
                  14);

        const auto plate = design.hasHandle ? Vec3 {0.247f, 0.073f, 0.043f}
                                            : Vec3 {0.189f, 0.1f, 0.043f};

        for (auto facing: facings)
            addBox({0.f, design.hasHandle ? 0.8f : 0.657f, 0.298f * facing}, plate);

        paint(design.band);
        addTurned(std::array {ProfileRing {0.312f, 0.7535f},
                              ProfileRing {0.312f, 0.8565f}},
                  12);

        if (!design.hasHandle)
            return;

        paint(slate);
        addBox({0.f, 0.901f, -0.294f}, {0.213f, 0.077f, 0.067f});

        paint(0x6a706d);
        addRod({-0.109f, 0.925f, -0.293f}, {0.109f, 0.925f, -0.293f}, 0.02f, 6);
    }

    // What is seen through the opening.
    void addBasketWell(float radius, float top)
    {
        constexpr auto fill = 0.711f;

        paint(0x141613);
        addTurned(std::array {ProfileRing {radius, top},
                              ProfileRing {radius, fill},
                              ProfileRing {0.f, fill}},
                  12);
    }

    void addRecyclingBin(std::uint32_t lid, bool hasRoundSlot)
    {
        constexpr auto sides = 12;
        constexpr auto lidTop = 0.985f;

        paint(slate);
        addTurned(std::array {ProfileRing {0.321f, belowGround},
                              ProfileRing {0.321f, 0.135f},
                              ProfileRing {0.312f, 0.135f}},
                  sides);

        paint(chrome);
        addTurned(
            std::array {ProfileRing {0.312f, 0.135f}, ProfileRing {0.312f, 0.869f}},
            sides);

        paint(lid);
        addTurned(std::array {ProfileRing {0.312f, 0.869f},
                              ProfileRing {0.33f, 0.869f},
                              ProfileRing {0.33f, lidTop},
                              ProfileRing {0.f, lidTop}},
                  sides);

        for (auto facing: facings)
            addBox({0.f, 0.606f, 0.293f * facing}, {0.236f, 0.242f, 0.039f});

        paint(soot);

        if (hasRoundSlot)
            addCylinder(lidTop, 0.012f, 0.114f, sides);
        else
            addBox({0.f, 0.991f, 0.f}, {0.389f, 0.012f, 0.106f});
    }

    // Its hopper is towards plus z.
    void addCompactor()
    {
        paint(slate);
        addBox({0.f, 0.604f, 0.f}, {0.615f, 1.297f, 0.594f});

        paint(darkPaint);
        addBox({0.f, 1.261f, 0.f}, {0.644f, 0.083f, 0.63f});
        addBox({0.f, 1.073f, 0.331f}, {0.461f, 0.134f, 0.021f});
        addBox({0.f, 0.133f, 0.319f}, {0.362f, 0.043f, 0.035f});

        constexpr auto solarPanel = 0x19253au;
        paint(solarPanel);
        addBox({0.f, 1.307f, 0.f}, {0.529f, 0.012f, 0.526f});

        paint(soot);
        addBox({0.f, 0.99f, 0.315f}, {0.504f, 0.322f, 0.039f});

        paint(steel);
        addBox({0.f, 0.941f, 0.356f}, {0.326f, 0.041f, 0.054f});

        for (auto side: facings)
            addBox({0.292f * side, 0.635f, 0.302f}, {0.037f, 1.205f, 0.036f});
    }

    // Along x. The back is towards plus z.
    void addBench(const BenchDesign& design)
    {
        constexpr auto frame = 0x282e2fu;
        constexpr auto seat = 0x3a4140u;
        const auto [seatLength, hasBack, isWooden] = design;
        const auto leg = 0.37f * seatLength;

        paint(frame);

        for (auto side: facings)
        {
            addBox({leg * side, 0.19f, 0.f}, {0.074f, 0.47f, 0.387f});
            addBox({leg * side, 0.001f, 0.f}, {0.121f, 0.095f, 0.486f});
            addBox({0.f, 0.383f, 0.197f * side},
                   {seatLength - 0.1f, 0.069f, 0.052f});
        }

        const auto outerArmrest = 0.5f * seatLength - 0.045f;
        const auto armrestHeight = hasBack ? 0.67f : 0.575f;

        for (auto side: facings)
        {
            addArmrest(outerArmrest * side, armrestHeight);

            if (!isWooden)
                addArmrest(outerArmrest * side / 3.f, armrestHeight);
        }

        if (hasBack)
            for (auto side: facings)
                addRod({leg * side, 0.373f, 0.192f},
                       {leg * side, 0.839f, 0.23f},
                       0.034f,
                       5);

        paint(seat);

        if (isWooden)
            useTint();

        for (auto slat = 0; slat < 6; ++slat)
            addBox({0.f, 0.434f, -0.219f + 0.0876f * (float) slat},
                   {seatLength, 0.046f, 0.078f});

        if (!hasBack)
            return;

        for (auto slat = 0; slat < 4; ++slat)
            addBox({0.f,
                    0.554f + 0.091f * (float) slat,
                    0.192f + 0.011f * (float) slat},
                   {seatLength, 0.079f, 0.036f});
    }

    void addArmrest(float x, float height)
    {
        constexpr auto seatTop = 0.426f;

        addBox({x, height, -0.028f}, {0.04f, 0.034f, 0.365f});

        for (auto z: {-0.194f, 0.14f})
            addBox({x, 0.5f * (seatTop + height), z},
                   {0.041f, height - seatTop, 0.037f});
    }

    // `x` and `z` are its width and depth.
    void addPlinth(float x, float z, float top)
    {
        addBox({0.f, 0.5f * (top + plinthBottom), 0.f}, {x, top - plinthBottom, z});
    }

    // The screens are towards plus and minus x, and the keypad towards minus z. Its
    // tint is what the screens show.
    void addPhoneKiosk()
    {
        paint(0x484e50);
        addPlinth(0.358f, 0.842f, 0.22f);

        paint(0x747b7b);
        addBox({0.f, 0.246f, 0.f}, {0.346f, 0.051f, 0.822f});

        paint(steel);
        addBox({0.f, 1.475f, 0.f}, {0.326f, 2.967f, 0.815f});

        paint(slate);
        addBox({0.f, 2.936f, 0.f}, {0.334f, 0.039f, 0.829f});

        paint(darkPaint);
        addBox({0.f, 3.006f, 0.f}, {0.323f, 0.17f, 0.809f});

        for (auto side: facings)
        {
            paint(soot);
            addBox({0.163f * side, 1.797f, 0.f}, {0.01f, 1.284f, 0.728f});

            useTint();
            addBox({0.166f * side, 1.802f, 0.f}, {0.012f, 1.208f, 0.678f});

            paint(0xc8cccb);
            addBox({0.163f * side, 0.696f, 0.f}, {0.014f, 0.674f, 0.658f});
        }

        paint(slate);
        addBox({0.f, 1.236f, -0.409f}, {0.242f, 0.555f, 0.014f});

        paint(0xac2329);
        addBox({0.f, 1.079f, -0.424f}, {0.142f, 0.037f, 0.016f});
    }

    // Open towards plus z, with the poster's panel at plus x. The back has only the
    // frames of its glass. Its tint is the poster's.
    void addBusShelter()
    {
        constexpr auto back = -0.555f;

        for (auto x: {-1.834f, 0.728f, 1.834f})
        {
            paint(steel);
            addBox({x, 1.223f, back}, {0.118f, 2.477f, 0.14f});

            paint(slate);
            addBox({x, 0.095f, back}, {0.156f, 0.28f, 0.177f});
        }

        addShelterRoof();
        addShelterSeat();

        paint(steel);

        for (auto height: {0.288f, 1.328f, 2.303f})
        {
            addBox({-0.562f, height, back}, {2.473f, 0.045f, 0.091f});
            addBox({1.281f, height, back}, {1.f, 0.045f, 0.091f});
        }

        paint(slate);
        addBox({0.755f, 1.444f, -0.553f}, {0.416f, 0.577f, 0.154f});

        constexpr auto panelX = 1.741f;
        addBox({panelX, 1.296f, 0.f}, {0.167f, 2.238f, 1.137f});
        addBox({panelX, 0.11f, 0.f}, {0.105f, 0.31f, 0.62f});

        useTint();

        for (auto side: facings)
            addBox({panelX + 0.084f * side, 1.296f, 0.f}, {0.01f, 2.053f, 0.999f});
    }

    void addShelterRoof()
    {
        paint(0xa8a8a1);
        addBox({0.f, 2.484f, 0.f}, {4.12f, 0.169f, 1.375f});

        paint(slate);
        addBox({0.f, 2.399f, 0.66f}, {4.12f, 0.052f, 0.044f});
        addBox({-0.266f, 2.467f, 0.69f}, {1.462f, 0.147f, 0.012f});

        constexpr auto busSignBlue = 0x11497bu;
        paint(busSignBlue);
        addBox({-1.414f, 2.199f, 0.583f}, {0.715f, 0.492f, 0.119f});
    }

    void addShelterSeat()
    {
        constexpr auto middle = -0.554f;

        paint(steel);

        for (auto slat = 0; slat < 5; ++slat)
            addBox({middle, 0.471f, -0.391f + 0.099f * (float) slat},
                   {2.163f, 0.064f, 0.089f});

        for (auto side: facings)
            addBox({middle + 0.853f * side, 0.21f, -0.198f}, {0.063f, 0.5f, 0.337f});

        paint(slate);

        for (auto armrest = 0; armrest < 4; ++armrest)
        {
            constexpr auto rear = -0.334f;
            constexpr auto front = -0.031f;
            const auto x = -1.591f + 0.692f * (float) armrest;

            addBox({x, 0.635f, 0.5f * (rear + front)}, {0.04f, 0.04f, 0.343f});

            for (auto z: {rear, front})
                addBox({x, 0.52f, z}, {0.04f, 0.23f, 0.04f});
        }
    }

    static constexpr auto railingGreen = 0x0b5a3cu;
    static constexpr auto railingHalfWidth = 0.722f;

    // The way down starts at plus x. Its tint is the lamps'.
    void addSubwayStairs()
    {
        addStairwell();

        for (auto side: facings)
        {
            addStairRailing(side);
            addStairSign(side);
            addStairLamp({2.f, 0.f, railingHalfWidth * side});
        }

        addStairBack();
    }

    // Flat, on top of the pavement: the steps darken on the way down.
    void addStairwell()
    {
        constexpr auto numSteps = 9;
        constexpr auto firstStep = 1.9f;
        constexpr auto stepLength = 0.285f;

        paint(0x0a0c0c);
        addBox({0.f, -0.01f, 0.f}, {4.192f, 0.07f, 1.534f});

        for (auto step = 0; step < numSteps; ++step)
        {
            constexpr auto shades = std::array {0x6a6861u,
                                                0x57554fu,
                                                0x46453fu,
                                                0x383732u,
                                                0x2c2b28u,
                                                0x222220u,
                                                0x1a1a19u,
                                                0x141514u,
                                                0x0f1110u};

            paint(shades[(std::size_t) step]);
            addBox({firstStep - stepLength * (float) step, 0.024f, 0.f},
                   {0.62f * stepLength, 0.016f, 1.335f});
        }

        constexpr auto warningYellow = 0xdeb544u;
        paint(warningYellow);
        addBox({2.03f, 0.03f, 0.f}, {0.11f, 0.03f, 1.43f});
    }

    void addStairRailing(float side)
    {
        const auto z = railingHalfWidth * side;

        paint(railingGreen);
        addBox({0.f, 0.114f, z}, {4.164f, 0.313f, 0.108f});
        addBox({0.f, 1.149f, z}, {4.164f, 0.089f, 0.095f});

        for (auto x: {-2.f, 0.f, 2.f})
        {
            addBox({x, 0.612f, z}, {0.096f, 1.24f, 0.101f});
            addBox({x, 1.224f, z}, {0.142f, 0.045f, 0.142f});
        }

        for (auto baluster = 0; baluster < 21; ++baluster)
            addBaluster(-1.91f + 0.189f * (float) baluster, z);

        paint(chrome);
        addRod({2.f, 0.945f, 0.85f * z}, {0.6f, 0.041f, 0.85f * z}, 0.028f, 5);
    }

    void addBaluster(float x, float z)
    {
        addRod({x, 0.25f, z}, {x, 1.12f, z}, 0.025f, 4);
    }

    void addStairBack()
    {
        paint(railingGreen);
        addBox({-2.f, 0.166f, 0.f}, {0.097f, 0.236f, 1.386f});
        addBox({-2.f, 1.147f, 0.f}, {0.097f, 0.088f, 1.386f});

        for (auto baluster = -3; baluster <= 3; ++baluster)
            addBaluster(-2.f, 0.182f * (float) baluster);
    }

    void addStairSign(float side)
    {
        constexpr auto x = 0.813f;
        const auto z = railingHalfWidth * side;

        paint(0x131715);
        addBox({x, 0.838f, z}, {2.169f, 0.537f, 0.143f});

        paint(0xf0eee6);
        addBox({x, 1.064f, z}, {2.1f, 0.016f, 0.149f});
    }

    // A globe that is milky below and coloured above.
    void addStairLamp(const Vec3& foot)
    {
        constexpr auto radius = 0.17f;
        constexpr auto middle = 1.916f;
        constexpr auto diagonal = 0.7071f * radius;
        constexpr auto sides = 10;

        paint(railingGreen);
        addRod(foot + Vec3 {0.f, 1.24f, 0.f},
               foot + Vec3 {0.f, 1.779f, 0.f},
               0.058f,
               6);
        addTurned(std::array {ProfileRing {0.058f, 1.65f},
                              ProfileRing {0.134f, 1.79f},
                              ProfileRing {0.f, 1.79f}},
                  8,
                  foot);

        paint(0xeee9d6);
        addTurned(std::array {ProfileRing {0.f, middle - radius},
                              ProfileRing {diagonal, middle - diagonal},
                              ProfileRing {radius, middle}},
                  sides,
                  foot);

        useTint();
        addTurned(std::array {ProfileRing {radius, middle},
                              ProfileRing {diagonal, middle + diagonal},
                              ProfileRing {0.f, middle + radius}},
                  sides,
                  foot);
    }

    // Serves towards minus z, and turns its posters to the road.
    void addNewsstand()
    {
        paint(0x36403d);
        addPlinth(3.169f, 1.381f, 0.028f);

        paint(steel);
        addBox({0.f, 0.411f, 0.f}, {3.204f, 0.884f, 1.412f});
        addBox({0.f, 1.574f, 0.654f}, {3.204f, 1.472f, 0.108f});

        paint(chrome);
        addBox({0.f, 2.394f, 0.f}, {3.205f, 0.206f, 1.412f});
        addBox({0.f, 0.88f, -0.403f}, {3.291f, 0.026f, 0.776f});

        for (auto side: facings)
        {
            paint(chrome);
            addBox({1.53f * side, 1.568f, 0.f}, {0.145f, 1.47f, 1.4f});

            paint(slate);
            addBox({1.574f * side, 1.385f, 0.f}, {0.077f, 2.302f, 1.212f});
        }

        paint(slate);
        addBox({0.f, 0.836f, -0.664f}, {3.301f, 0.069f, 0.276f});

        paint(steel);
        addBox({0.f, 2.615f, 0.f}, {3.371f, 0.246f, 1.541f});

        paint(slate);
        addBox({0.f, 2.723f, 0.f}, {3.361f, 0.027f, 1.552f});

        addNewsstandPosters();
        addNewsstandCounter();
        addNewsstandFridge();
        addNewsstandPress();
    }

    void addNewsstandPosters()
    {
        constexpr auto blue = 0x3c6078u;
        constexpr auto ochre = 0xb07a45u;

        paint(slate);
        addBox({0.f, 1.519f, 0.721f}, {3.145f, 1.84f, 0.061f});

        for (auto side: facings)
        {
            paint(side > 0.f ? blue : ochre);
            addBox({1.042f * side, 1.5f, 0.751f}, {0.974f, 1.769f, 0.012f});
            addBox({1.613f * side, 1.381f, 0.f}, {0.012f, 2.216f, 1.128f});

            paint(chrome);
            addBox({0.536f * side, 1.53f, 0.761f}, {0.031f, 1.797f, 0.048f});
        }
    }

    void addNewsstandCounter()
    {
        paint(0x232a29);
        addBox({0.f, 1.56f, 0.513f}, {2.975f, 1.501f, 0.211f});

        // Goods on the shelves behind the seller.
        constexpr auto goods = std::array {
            0xa5432fu, 0xd0a83eu, 0x3d6e8cu, 0x5f8248u, 0xc9c0a8u, 0x8c4a6bu};
        auto item = std::size_t {0};

        for (auto height: {1.68f, 1.88f, 2.08f})
            for (auto x: {-0.48f, 0.f, 0.48f})
            {
                paint(goods[item++ % goods.size()]);
                addBox({x, height, 0.38f}, {0.44f, 0.13f, 0.08f});
            }

        paint(slate);
        addBox({0.132f, 0.96f, -0.5f}, {0.33f, 0.22f, 0.2f});

        paint(0x7a4c33);
        addBox({0.063f, 0.975f, -0.656f}, {0.949f, 0.12f, 0.167f});

        paint(0x202b2c);
        addBox({0.f, 2.369f, -0.729f}, {2.958f, 0.207f, 0.069f});

        paint(slate);
        addBox({0.f, 2.262f, -0.546f}, {3.023f, 0.051f, 0.409f});

        paint(0xf5eed4);
        addBox({0.f, 2.213f, -0.668f}, {1.32f, 0.036f, 0.048f});
    }

    void addNewsstandFridge()
    {
        constexpr auto x = 1.032f;

        paint(steel);
        addBox({x, 1.571f, -0.246f}, {0.788f, 1.439f, 0.738f});

        paint(darkPaint);
        addBox({x, 1.549f, -0.612f}, {0.756f, 1.303f, 0.059f});

        paint(0x3f5b63);
        addBox({x, 1.554f, -0.64f}, {0.667f, 1.2f, 0.012f});

        paint(chrome);
        addBox({0.678f, 1.514f, -0.67f}, {0.021f, 0.429f, 0.087f});
    }

    void addNewsstandPress()
    {
        constexpr auto x = -1.104f;

        paint(slate);
        addBox({x, 1.563f, -0.231f}, {0.727f, 1.435f, 0.719f});

        constexpr auto covers =
            std::array {0xb23a34u, 0xd9cfb4u, 0x2f6a8fu, 0xd3a53au, 0x4b7a56u};
        auto cover = std::size_t {0};

        for (auto shelf: {1.332f, 1.633f, 1.941f})
        {
            paint(chrome);
            addBox({x, shelf, -0.627f}, {0.746f, 0.031f, 0.139f});

            for (auto offset: {-0.18f, 0.18f})
            {
                paint(covers[cover++ % covers.size()]);
                addBox({x + offset, shelf + 0.13f, -0.61f}, {0.32f, 0.23f, 0.05f});
            }
        }
    }

    // It has doors towards plus and minus z.
    void addSubwayElevator()
    {
        paint(slate);
        addPlinth(2.198f, 1.8f, 0.01f);
        addBox({0.f, 1.418f, 0.f}, {2.21f, 2.875f, 1.816f});

        paint(0x546972);
        addBox({0.f, 1.399f, 0.f}, {2.132f, 2.776f, 1.867f});

        paint(darkPaint);
        addBox({0.f, 2.922f, 0.f}, {2.234f, 0.206f, 1.839f});

        paint(0x808782);
        addBox({0.f, 3.037f, 0.f}, {2.207f, 0.034f, 1.817f});

        for (auto side: facings)
            addElevatorDoors(side);
    }

    void addElevatorDoors(float side)
    {
        paint(darkPaint);
        addBox({0.f, 1.075f, 0.931f * side}, {1.402f, 2.15f, 0.024f});

        paint(steel);
        addBox({0.f, 1.064f, 0.951f * side}, {1.277f, 2.128f, 0.02f});

        paint(slate);
        addBox({0.f, 1.067f, 0.972f * side}, {0.025f, 2.131f, 0.011f});

        for (auto leaf: facings)
        {
            paint(0x182b30);
            addBox({0.32f * leaf, 1.72f, 0.96f * side}, {0.42f, 0.5f, 0.012f});
        }

        paint(0x111518);
        addBox({0.f, 2.48f, 0.942f * side}, {1.93f, 0.487f, 0.024f});

        paint(0xf0eee6);
        addBox({0.f, 2.685f, 0.955f * side}, {1.86f, 0.016f, 0.01f});

        paint(chrome);
        addBox({0.835f * side, 1.11f, 0.942f * side}, {0.142f, 0.271f, 0.024f});
    }

    // This and what children climb on are from city/amenities.js.
    void addBasketballHoop()
    {
        constexpr auto orange = 0xe56a32u;
        constexpr auto rimHeight = 3.05f;
        constexpr auto board = hoopReach - 0.375f;
        constexpr auto boardHeight = 3.478f;

        useTint();
        addRod({0.f, belowGround, 0.f}, {0.f, 3.195f, 0.f}, 0.088f, 8);
        addRod({0.f, 2.745f, 0.f}, {0.f, 3.51f, board}, 0.074f, 6);

        paint(0x15435c);
        addCylinder(0.578f, 1.164f, 0.113f, 8);

        paint(steel);
        addBox({0.f, boardHeight, board}, {1.807f, 1.069f, 0.076f});

        paint(0xe5e4dc);
        addBox({0.f, boardHeight, board + 0.046f}, {1.735f, 0.996f, 0.024f});

        for (auto side: facings)
        {
            useTint();
            addRod({0.f, 3.18f, 0.f}, {0.596f * side, 3.733f, board}, 0.039f, 5);

            paint(orange);
            addBox({0.306f * side, 3.311f, board + 0.07f}, {0.039f, 0.451f, 0.028f});
            addBox({0.f, 3.311f + 0.22f * side, board + 0.07f},
                   {0.643f, 0.04f, 0.028f});
        }

        addBox({0.f, 3.067f, hoopReach - 0.221f}, {0.179f, 0.079f, 0.301f});

        constexpr auto rim = 0.233f;
        constexpr auto wire = 0.0154f;
        addTurned(std::array {ProfileRing {rim - wire, wire},
                              ProfileRing {rim - wire, -wire},
                              ProfileRing {rim + wire, -wire},
                              ProfileRing {rim + wire, wire},
                              ProfileRing {rim - wire, wire}},
                  18,
                  {0.f, rimHeight, hoopReach});

        addHoopNet(rimHeight);
    }

    void addHoopNet(float rimHeight)
    {
        constexpr auto numCords = 9;
        constexpr auto twist = 0.38f;

        const auto pointAt = [](float angle, float radius, float height)
        {
            return Vec3 {radius * std::sin(angle),
                         height,
                         hoopReach + radius * std::cos(angle)};
        };

        paint(0xf4eee2);

        for (auto cord = 0; cord < numCords; ++cord)
        {
            const auto angle =
                2.f * std::numbers::pi_v<float> * (float) cord / (float) numCords;
            const auto top = pointAt(angle, 0.211f, rimHeight - 0.008f);

            for (auto side: facings)
                addRod(top,
                       pointAt(angle + side * twist, 0.134f, rimHeight - 0.388f),
                       0.0073f,
                       3);
        }
    }

    static constexpr auto playDeck = 1.466f;
    static constexpr auto lowPlayDeck = 1.176f;
    static constexpr auto playRailingReach = 0.716f;
    static constexpr auto playPost = 0x405257u;
    static constexpr auto playYellow = 0xebb43au;

    void addPlayFrame(float deck)
    {
        paint(playPost);

        for (auto side: facings)
            for (auto end: facings)
                addRod({playPostsReach * side, plinthBottom, playPostsReach * end},
                       {playPostsReach * side, 2.764f, playPostsReach * end},
                       0.069f,
                       6);

        addBox({0.f, 2.697f, 0.f}, {2.024f, 0.103f, 2.024f});

        useTint();
        addBox({-playRailingReach, deck + 0.966f, 0.f}, {0.078f, 0.078f, 1.464f});
    }

    void addPlayRoof()
    {
        useTint();
        addPyramid(2.68f, 3.48f, 1.012f);
    }

    void addPlayDeck(float deck, float railingSide)
    {
        useTint();
        addBox({0.f, deck, 0.f}, {1.508f, 0.163f, 1.508f});

        for (auto bar = -2; bar <= 2; ++bar)
            addBox({playRailingReach * railingSide,
                    deck + 0.509f,
                    0.239f * (float) bar},
                   {0.055f, 0.94f, 0.055f});

        paint(playYellow);

        for (auto side: facings)
            addRod({0.66f * side, deck + 0.072f, -0.686f},
                   {0.66f * side, 0.f, -1.581f},
                   0.053f,
                   5);

        for (auto rung = 0; rung < 5; ++rung)
        {
            const auto y = deck * (float) rung / 5.f + 0.174f;
            const auto z = -1.562f + 0.164f * (float) rung;
            addRod({-0.66f, y, z}, {0.66f, y, z}, 0.033f, 4);
        }
    }

    void addPlayBridge()
    {
        constexpr auto railingAlongZ = 0.447f;

        paint(playPost);
        addBox({0.f, playDeck, 0.f}, {playBridgeLength, 0.116f, playBridgeWidth});

        for (auto side: facings)
        {
            const auto z = railingAlongZ * side;

            paint(playYellow);
            addBox({0.f, playDeck + 0.771f, z}, {2.279f, 0.087f, 0.064f});

            paint(playPost);

            for (auto bar = -3; bar <= 3; ++bar)
            {
                const auto x = 0.29f * (float) bar;
                addRod({x, playDeck, z}, {x, playDeck + 0.778f, z}, 0.022f, 4);
            }
        }
    }

    // On a square with sides along x and z.
    void addPyramid(float bottom, float top, float reach)
    {
        for (auto side: facings)
        {
            const auto left = Vec3 {-reach * side, bottom, reach * side};
            const auto right = Vec3 {reach * side, bottom, reach * side};
            const auto back = Vec3 {reach * side, bottom, -reach * side};

            for (auto [from, to]: {std::pair {left, right}, std::pair {right, back}})
            {
                const auto peak = Vec3 {0.f, top, 0.f};
                const auto normal = normalize(cross(to - from, peak - from));
                const auto first = addVertex(from, normal);
                addTriangle(first, addVertex(to, normal), addVertex(peak, normal));
            }
        }
    }

    void addSlide(float deck)
    {
        constexpr auto start = 0.639f;
        constexpr auto end = 4.f;

        const auto top = Vec3 {0.f, deck + 0.02f, start};
        const auto foot = Vec3 {0.f, 0.14f, end};

        paint(playYellow);
        addSlopingPlate(top, foot, 0.925f);
        addBox({0.f, 0.05f, 0.5f * (end + slideEnd)},
               {0.907f, 0.19f, slideEnd - end});

        useTint();

        for (auto side: facings)
            addRod({0.461f * side, deck + 0.172f, start},
                   {0.461f * side, 0.239f, end},
                   0.087f,
                   6);
    }

    // Seen from both sides.
    void addSlopingPlate(const Vec3& top, const Vec3& foot, float width)
    {
        const auto half = Vec3 {0.5f * width, 0.f, 0.f};
        const auto up = normalize(cross(foot - top, half));

        for (auto side: facings)
        {
            const auto normal = up * side;
            const auto across = half * side;
            const auto lift = normal * 0.05f;
            const auto a = addVertex(top - across + lift, normal);
            const auto b = addVertex(foot - across + lift, normal);
            const auto c = addVertex(foot + across + lift, normal);
            const auto d = addVertex(top + across + lift, normal);
            addTriangle(a, b, c);
            addTriangle(a, c, d);
        }
    }

    // Its tint is that of the legs.
    void addSwings()
    {
        constexpr auto footBottom = -0.07f;
        constexpr auto barHeight = 2.374f;
        constexpr auto barReach = 1.449f;
        constexpr auto seatHeight = 0.479f;

        paint(playYellow);
        addRod({-barReach, barHeight, 0.f}, {barReach, barHeight, 0.f}, 0.073f, 6);

        for (auto side: facings)
        {
            useTint();

            for (auto end: facings)
                addRod({swingFeetAlongX * side, footBottom, swingFeetAlongZ * end},
                       {swingFeetAlongX * side, barHeight, 0.f},
                       0.059f,
                       6);

            const auto seat = swingSeatAlongX * side;
            paint(0x212726);
            addBox({seat, seatHeight, 0.f}, {swingSeatWidth, 0.043f, 0.28f});

            paint(0xa2aca6);

            for (auto chain: facings)
                addRod({seat + 0.209f * chain, seatHeight, 0.f},
                       {seat + 0.279f * chain, barHeight, 0.f},
                       0.012f,
                       3);
        }
    }

    // Its tint is that of the wall. `holdSide` is -1 to mirror the holds along x.
    void addClimbingWall(float holdSide)
    {
        constexpr auto ridgeHeight = 2.576f;
        constexpr auto wallBottom = -0.08f;
        constexpr auto lean = climbingFeetAlongZ / ridgeHeight;

        const auto pointAt = [](float x, float height)
        { return Vec3 {x, height, lean * (ridgeHeight - height)}; };

        paint(playPost);

        for (auto side: facings)
            addRod(pointAt(climbingFeetAlongX * side, plinthBottom),
                   pointAt(climbingFeetAlongX * side, ridgeHeight),
                   0.065f,
                   6);

        useTint();
        addSlopingPlate(pointAt(0.f, ridgeHeight), pointAt(0.f, wallBottom), 2.321f);

        for (auto row = 0; row < 6; ++row)
            for (auto column = 0; column < 3; ++column)
            {
                const auto x =
                    -0.756f + 0.72f * (float) column + 0.114f * (float) (row % 2);
                const auto y = 0.227f + 0.387f * (float) row;

                paint(playPaints[(std::size_t) (row * 3 + column)
                                 % playPaints.size()]);
                addBox({holdSide * x, y, 1.555f - 0.566f * y},
                       {0.135f, 0.118f, 0.135f});
            }
    }

    // Its tint is that of the two beams.
    void addMonkeyBars()
    {
        constexpr auto beamHeight = 2.376f;
        constexpr auto numBars = 8;

        for (auto side: facings)
        {
            paint(playPost);

            for (auto end: facings)
                addRod(
                    {monkeyPostsAlongX * side,
                     plinthBottom,
                     monkeyPostsAlongZ * end},
                    {monkeyPostsAlongX * side, beamHeight, monkeyPostsAlongZ * end},
                    monkeyPostRadius,
                    8);

            useTint();
            addBox({monkeyPostsAlongX * side, beamHeight, 0.f},
                   {0.094f, 0.089f, 3.f});
        }

        paint(playYellow);

        for (auto bar = 0; bar < numBars; ++bar)
        {
            const auto z = 0.402f * (float) bar - 1.4f;
            addRod({-monkeyPostsAlongX, 2.37f, z},
                   {monkeyPostsAlongX, 2.37f, z},
                   0.034f,
                   6);
        }
    }

    StreetObjectShapes shapes;
    StreetObjectPart* part = nullptr;
    std::uint32_t colour = 0;
    bool isTinted = false;
};
} // namespace

float StreetObjectPart::size() const
{
    const auto extent = bounds.maximum - bounds.minimum;
    return std::sqrt(std::max(extent.x, extent.z) * extent.y);
}

float StreetObjectPart::fadeEnd() const
{
    constexpr auto metresPerMetreOfSize = 170.f;
    constexpr auto farthest = 400.f;
    return std::min(metresPerMetreOfSize * size(), farthest);
}

float StreetObjectPart::largestShadowTexel() const
{
    constexpr auto leastTexelsAcross = 4.f;
    constexpr auto largest = 0.3f;
    return std::min(size() / leastTexelsAcross, largest);
}

StreetObjectShapes makeStreetObjectShapes()
{
    return StreetObjectBuilder {}.build();
}
} // namespace blendiny::Render
