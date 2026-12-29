// The bodies' proportions and curves are ported from Manhattan's parts/cars.js,
// Copyright (c) 2026 Blendi, under the MIT License. See THIRD_PARTY.md.

#include "CarBodywork.h"
#include "CarDetail.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace blendiny::Render
{
using Traffic::VehicleShell;
using Traffic::VehicleSize;

namespace PassengerCarBody
{
namespace
{
using CarFinishes::black;
using CarFinishes::chrome;
using CarFinishes::glass;
using CarFinishes::headLamp;
using CarFinishes::hollow;
using CarFinishes::indicatorOn;
using CarFinishes::lampHousing;
using CarFinishes::lining;
using CarFinishes::numberPlate;
using CarFinishes::paint;
using CarFinishes::tailLamp;
using CarFinishes::taxiSign;

constexpr auto pi = std::numbers::pi_v<float>;
constexpr auto bodyBottom = 0.155f;

float squared(float value)
{
    return value * value;
}

float toTheFourth(float value)
{
    return squared(squared(value));
}

// Along the car, as shares of half its length: how much the ends are rounded, and
// where the front and rear windows meet the body and the roof.
struct Lengthwise
{
    float rounding = 0.41f;
    float frontBase = 0.428f;
    float rearBase = 0.627f;
    float frontTop = 0.007f;
    float rearTop = 0.335f;
};

// The height where the body meets the windows, in metres: at the middle, how much
// it falls for each metre forward, at both ends, and how much it rises at the rear.
struct Shoulder
{
    float middle = 0.985f;
    float slope = 0.043f;
    float endDrop = 0.096f;
    float rearRise = 0.f;
};

// Metres.
struct Roof
{
    float camber = 0.069f;
    float endDrop = 0.069f;

    // From the body's side to the roof's edge.
    float inset = 0.216f;
};

enum class SideShape
{
    Rounded,
    Upright
};

// Metres, but for the ridge's height, a share of the side's.
struct Sides
{
    SideShape shape = SideShape::Rounded;
    float ridge = 0.026f;
    float ridgeHeight = 0.803f;
    float scallop = 0.016f;
    float flare = 0.024f;
};

// The rear side windows: how far their rear edge is ahead of the rear window's, at
// the bottom and the top, then the pillar between them in the same way, in metres
// ahead of the car's middle.
struct SideWindows
{
    float rearPillarBase = 0.214f;
    float rearPillarTop = 0.164f;
    float splitRearBase = 0.f;
    float splitRearTop = 0.f;
    float splitFrontBase = 0.f;
    float splitFrontTop = 0.f;
};

// Half widths at its bottom and top, as shares of the car's, and heights in metres.
struct Grille
{
    float bottomWidth = 0.325f;
    float topWidth = 0.549f;
    float bottom = 0.32f;
    float top = 0.684f;
};

// From where to where across the front, as shares of half the width, and the
// lowest height in metres.
struct HeadLamps
{
    float inner = 0.449f;
    float outer = 0.968f;
    float bottom = 0.559f;
};

struct PassengerCar
{
    Lengthwise lengthwise;
    Shoulder shoulder;
    Roof roof;
    Sides sides;
    SideWindows windows;
    Grille grille;
    HeadLamps headLamps;

    // Of the sills and wheel arches, which are black on taller cars.
    CarFinish cladding = black;
    float sillHeight = 0.273f;
    float flangeWidth = 0.055f;
};

constexpr auto suvShoulder = Shoulder {1.065f, 0.044f, 0.053f, 0.049f};
constexpr auto uprightShoulder = Shoulder {1.13f, 0.023f, 0.027f};
constexpr auto electricRoof = Roof {0.102f, 0.103f, 0.242f};

// So low and thin that it is only a slot.
constexpr auto noGrille = Grille {0.4f, 0.4f, 0.3f, 0.33f};
constexpr auto electricLamps = HeadLamps {0.404f, 0.955f, 0.606f};

PassengerCar electricCar()
{
    return {.lengthwise = {0.47f, 0.348f, 0.782f, -0.044f, 0.446f},
            .shoulder = {},
            .roof = electricRoof,
            .sides = {.ridge = 0.035f},
            .windows = {},
            .grille = noGrille,
            .headLamps = electricLamps,
            .cladding = paint,
            .sillHeight = 0.254f,
            .flangeWidth = 0.038f};
}

PassengerCar passengerCarOf(VehicleShell shell)
{
    auto saloon = PassengerCar {};
    saloon.cladding = paint;
    saloon.sillHeight = 0.254f;
    saloon.flangeWidth = 0.038f;

    switch (shell)
    {
        case VehicleShell::LargeSuv:
            return {.lengthwise = {0.227f, 0.406f, 0.886f, 0.154f, 0.812f},
                    .shoulder = uprightShoulder,
                    .roof = {0.052f, 0.022f, 0.108f},
                    .sides = {SideShape::Upright, 0.021f, 0.847f, 0.009f},
                    .windows = {0.173f, 0.164f, -1.241f, -1.218f, -1.073f, -1.067f},
                    .grille = {0.571f, 0.604f, 0.35f, 0.885f},
                    .headLamps = {0.608f, 0.975f, 0.686f}};
        case VehicleShell::PeopleCarrier:
            return {.lengthwise = {0.197f, 0.539f, 0.904f, 0.075f, 0.835f},
                    .shoulder = uprightShoulder,
                    .roof = {0.052f, 0.022f, 0.126f},
                    .sides = {SideShape::Upright, 0.017f, 0.847f, 0.009f},
                    .windows = {0.173f, 0.164f, -1.287f, -1.252f, -1.162f, -1.139f},
                    .grille = {0.431f, 0.607f, 0.521f, 0.814f},
                    .headLamps = {0.608f, 0.975f, 0.686f}};
        case VehicleShell::TaxiSuv:
            return {.lengthwise = {0.303f, 0.453f, 0.861f, 0.058f, 0.648f},
                    .shoulder = {1.098f, 0.044f, 0.053f, 0.017f},
                    .roof = {0.071f, 0.041f, 0.174f},
                    .sides = {SideShape::Rounded, 0.041f, 0.847f, 0.032f, 0.038f},
                    .windows = {0.218f, 0.162f, -1.132f, -0.973f, -1.027f, -0.854f},
                    .grille = {0.447f, 0.619f, 0.31f, 0.753f},
                    .headLamps = {.bottom = 0.649f},
                    .sillHeight = 0.34f};
        case VehicleShell::CompactSuv:
            return {.lengthwise = {0.36f, 0.428f, 0.817f, 0.025f, 0.598f},
                    .shoulder = suvShoulder,
                    .roof = {0.069f, 0.079f, 0.211f},
                    .sides = {SideShape::Rounded, 0.026f, 0.847f, 0.029f, 0.038f},
                    .windows = {0.173f, 0.164f, -1.141f, -1.079f, -1.036f, -0.991f},
                    .grille = {0.355f, 0.597f, 0.31f, 0.753f},
                    .headLamps = {.bottom = 0.715f}};
        case VehicleShell::Estate:
            return {.lengthwise = {0.41f, 0.428f, 0.817f, 0.007f, 0.708f},
                    .shoulder = {.rearRise = 0.033f},
                    .roof = {},
                    .sides = {},
                    .windows = {0.173f, 0.164f, -1.141f, -1.079f, -1.036f, -0.991f},
                    .grille = {0.404f, 0.516f, 0.473f, 0.701f},
                    .headLamps = {},
                    .cladding = paint,
                    .sillHeight = 0.254f,
                    .flangeWidth = 0.038f};
        case VehicleShell::Hatchback:
            saloon.lengthwise = {0.326f, 0.49f, 0.79f, 0.074f, 0.677f};
            saloon.shoulder.middle = 1.01f;
            saloon.windows.rearPillarBase = 0.209f;
            saloon.grille = {0.29f, 0.429f, 0.536f, 0.676f};
            return saloon;
        case VehicleShell::SportsSaloon:
            saloon.lengthwise = {0.47f, 0.369f, 0.793f, -0.03f, 0.42f};
            saloon.roof = {0.085f, 0.103f, 0.242f};
            saloon.sides.ridge = 0.035f;
            saloon.grille = {0.37f, 0.284f, 0.275f, 0.514f};
            return saloon;
        case VehicleShell::HybridSaloon:
            saloon.lengthwise = {0.36f, 0.456f, 0.701f, 0.061f, 0.448f};
            saloon.grille = {0.827f, 0.39f, 0.207f, 0.604f};
            return saloon;
        case VehicleShell::ElectricSaloon:
        case VehicleShell::ElectricCrossover:
            return electricCar();
        default:
            return saloon;
    }
}

// `forward` counts from the car's middle, `across` from -1 at the left side to 1 at
// the right, and `end` is 1 at the front and -1 at the rear.
class PassengerCarBuilder
{
public:
    PassengerCarBuilder(CarSurfaces& target, VehicleShell shellToBuild)
        : surfaces(target)
        , shell(shellToBuild)
        , size(Traffic::sizeOf(shellToBuild))
        , car(passengerCarOf(shellToBuild))
        , halfLength(0.5f * size.length)
        , corner(halfLength - car.lengthwise.rounding)
        , frontAxle(-axlesOf(shellToBuild).frontZ)
        , rearAxle(-axlesOf(shellToBuild).rearZ)
        , frontBase(halfLength * car.lengthwise.frontBase)
        , rearBase(-halfLength * car.lengthwise.rearBase)
        , frontTop(halfLength * car.lengthwise.frontTop)
        , rearTop(-halfLength * car.lengthwise.rearTop)
    {
    }

    void build()
    {
        surfaces.addBox(hollow,
                        carPoint(0.f, 0.f, 0.27f),
                        {size.width - 0.61f, 0.145f, size.length - 0.414f});

        for (auto side: {-1.f, 1.f})
        {
            addFlank(side);
            addSideWindows(side);
            addDoors(side);
            addMirror(side);
        }

        addRoof();
        addCabin();
        addTaxiSign();
        addEnd(1.f);
        addEnd(-1.f);
        addFront();
        addRear();
        addCarWheels(surfaces, shell, wheelInset);
    }

private:
    static constexpr auto wheelInset = 0.133f;
    static constexpr auto archClearance = 0.047f;

    // In front of the surface below, so that both can be told apart far away.
    static constexpr auto proud = 0.012f;

    float shoulderAt(float forward) const
    {
        const auto& shoulder = car.shoulder;
        const auto towardsRear = std::clamp((-forward - 0.946f) / 0.91f, 0.f, 1.f);

        return shoulder.middle - shoulder.slope * forward
               - shoulder.endDrop * toTheFourth(forward / halfLength)
               + shoulder.rearRise * towardsRear;
    }

    float halfWidthAt(float forward, float up) const
    {
        const auto& sides = car.sides;
        const auto rise = (up - bodyBottom) / (shoulderAt(forward) - bodyBottom);
        const auto axle = forward < 0.f ? rearAxle : frontAxle;

        const auto taper = std::pow(std::abs(forward) / halfLength, 6.f);
        const auto tuck = std::pow(std::max(1.f - rise, 0.f), 3.f);
        const auto bulge = std::sin(rise * pi);

        constexpr auto sharpnessForFewVertices = 40.f;
        const auto crease = [&](float height)
        { return std::exp(-sharpnessForFewVertices * squared(rise - height)); };

        const auto pressed =
            sides.ridge * crease(sides.ridgeHeight) - sides.scallop * crease(0.344f)
            + sides.flare * std::exp(-2.98f * squared(forward - axle)) * bulge;

        const auto widest = 0.5f * size.width + pressed;

        if (sides.shape == SideShape::Upright)
            return widest - (forward < 0.f ? 0.022f : 0.052f) * taper - 0.025f * tuck
                   - 0.03f * rise + 0.009f * bulge;

        return widest - 0.084f * taper - 0.082f * tuck - 0.046f * rise
               + 0.028f * bulge;
    }

    CarFlank flankOn(float side) const
    {
        return {surfaces,
                [this](float forward, float up) { return halfWidthAt(forward, up); },
                side};
    }

    Vec3 shoulderPoint(float forward, float across) const
    {
        const auto up = shoulderAt(forward);
        return carPoint(forward, across * halfWidthAt(forward, up), up);
    }

    Vec3 roofPoint(float forward, float across) const
    {
        const auto along = 2.f * (forward - rearTop) / (frontTop - rearTop) - 1.f;
        const auto edge =
            size.height - car.roof.camber - car.roof.endDrop * squared(along);
        const auto halfWidth = 0.5f * size.width - car.roof.inset
                               - 0.027f * squared(forward / halfLength);

        return carPoint(forward,
                        across * halfWidth,
                        edge + car.roof.camber * (1.f - squared(across)));
    }

    // Between the shoulder and the roof, `share` of the way up.
    Vec3 cabinPoint(float base, float top, float share, float across) const
    {
        const auto bulge = std::pow(std::abs(across), 8.f) * std::sin(share * pi);
        const auto from = shoulderPoint(base, across);
        const auto to = roofPoint(top, across);

        return from + (to - from) * share
               + Vec3 {std::copysign(0.033f, across), 0.022f, 0.f} * bulge;
    }

    Vec3 endPoint(float end, float across, float up, float out = 0.f) const
    {
        const auto top = shoulderAt(end * corner);
        const auto lean =
            0.06f * squared(std::clamp((up - 0.5f) / (top - 0.5f), 0.f, 1.f))
            + 0.05f * squared(std::clamp((0.32f - up) / 0.165f, 0.f, 1.f));
        const auto forward = halfLength
                             - car.lengthwise.rounding * toTheFourth(across)
                             - lean * (1.f - squared(toTheFourth(across))) + out;

        return carPoint(end * forward, across * halfWidthAt(end * corner, up), up);
    }

    void addFlank(float side) const
    {
        const auto flank = flankOn(side);
        const auto archRadius = size.wheelRadius + archClearance;
        const auto rearDoorEdge = rearAxle + archRadius;
        const auto frontDoorEdge = frontAxle - archRadius;

        struct Panel
        {
            float from = 0.f;
            float to = 0.f;
            int columns = 0;
        };

        const auto panels = std::array {Panel {-corner, rearAxle - archRadius, 3},
                                        Panel {rearDoorEdge, frontDoorEdge, 6},
                                        Panel {frontAxle + archRadius, corner, 3}};

        for (const auto& [from, to, columns]: panels)
            flank.addGrid(paint,
                          columns,
                          7,
                          [&](float u, float v)
                          {
                              const auto forward = std::lerp(from, to, u);
                              return flank.at(
                                  forward,
                                  std::lerp(bodyBottom, shoulderAt(forward), v));
                          });

        for (auto axle: {rearAxle, frontAxle})
            flank.addWheelArch({.axle = axle,
                                .wheelRadius = size.wheelRadius,
                                .radius = archRadius,
                                .bottom = bodyBottom,
                                .flange = car.cladding,
                                .flangeWidth = car.flangeWidth},
                               [this](float forward)
                               { return shoulderAt(forward); });

        flank.addGrid(black,
                      5,
                      1,
                      [&](float u, float v)
                      {
                          return flank.at(std::lerp(rearDoorEdge, frontDoorEdge, u),
                                          std::lerp(0.15f, car.sillHeight, v),
                                          0.02f);
                      });
    }

    void addSideWindows(float side) const
    {
        struct Edge
        {
            float base = 0.f;
            float top = 0.f;
        };

        const auto& windows = car.windows;
        const auto brow =
            std::min(-0.119f,
                     frontTop - 0.096f
                         - std::min(0.174f, (frontTop - rearTop - 0.376f) * 0.303f));

        const auto rear = Edge {rearBase, rearTop};
        const auto rearPillar = Edge {rearBase + windows.rearPillarBase,
                                      rearTop + windows.rearPillarTop};
        const auto splitRear = Edge {windows.splitRearBase, windows.splitRearTop};
        const auto splitFront = Edge {windows.splitFrontBase, windows.splitFrontTop};
        const auto middleRear = Edge {-0.225f, brow - 0.116f};
        const auto middleFront = Edge {-0.111f, brow};
        const auto frontPillar = Edge {frontBase - 0.127f, frontTop - 0.096f};
        const auto front = Edge {frontBase, frontTop};

        const auto addBand = [&](const CarFinish& finish,
                                 int columns,
                                 int rows,
                                 const Edge& from,
                                 const Edge& to,
                                 float lowest,
                                 float highest,
                                 float out,
                                 float facing = 1.f)
        {
            surfaces.addGrid(finish,
                             columns,
                             rows,
                             {side * facing, 0.f, 0.f},
                             [&](float u, float v)
                             {
                                 return cabinPoint(std::lerp(from.base, to.base, u),
                                                   std::lerp(from.top, to.top, u),
                                                   std::lerp(lowest, highest, v),
                                                   side)
                                        + Vec3 {side * out, 0.f, 0.f};
                             });
        };

        const auto addPart = [&](const CarFinish& finish,
                                 int columns,
                                 const Edge& from,
                                 const Edge& to)
        { addBand(finish, columns, 3, from, to, 0.f, 1.f, 0.f); };

        const auto addPillar = [&](const CarFinish& finish,
                                   int columns,
                                   const Edge& from,
                                   const Edge& to)
        {
            addPart(finish, columns, from, to);
            addBand(lining, columns, 3, from, to, 0.f, 1.f, 0.f, -1.f);
        };

        addPillar(paint, 2, rear, rearPillar);

        if (formOf(shell) == CarForm::Suv)
        {
            addPart(glass, 3, rearPillar, splitRear);
            addPillar(black, 1, splitRear, splitFront);
            addPart(glass, 3, splitFront, middleRear);
        }
        else
        {
            addPart(glass, 4, rearPillar, middleRear);
        }

        addPillar(black, 1, middleRear, middleFront);
        addPart(glass, 4, middleFront, frontPillar);
        addPillar(paint, 1, frontPillar, front);

        addBand(black, 6, 1, rearPillar, frontPillar, 0.f, 0.055f, proud);
        addBand(black, 6, 1, rearPillar, frontPillar, 0.94f, 0.995f, proud);
    }

    void addDoors(float side) const
    {
        constexpr auto seamWidth = 0.011f;
        const auto flank = flankOn(side);
        const auto rearSeam = rearAxle + 0.209f;

        struct Seam
        {
            float top = 0.f;
            float bottom = 0.f;
            float lowest = 0.f;
        };

        const auto seams =
            std::array {Seam {rearSeam, rearSeam + 0.131f, 0.693f},
                        Seam {-0.158f, -0.213f, 0.185f},
                        Seam {frontBase - 0.014f, frontBase - 0.069f, 0.185f}};

        for (const auto& [top, bottom, lowest]: seams)
            flank.addGrid(black,
                          1,
                          6,
                          [&](float u, float v)
                          {
                              const auto forward =
                                  std::lerp(bottom, top, v) + seamWidth * u;
                              const auto up =
                                  std::lerp(lowest, shoulderAt(forward), v);
                              return flank.at(forward, up, 0.008f);
                          });

        for (auto forward: {rearSeam + 0.203f, 0.012f})
        {
            const auto up = shoulderAt(forward) - 0.099f;
            surfaces.addBox(black, flank.at(forward, up), {0.05f, 0.03f, 0.18f});
        }
    }

    void addMirror(float side) const
    {
        const auto middle = shoulderPoint(frontBase - 0.187f, side)
                            + carPoint(-0.033f, side * 0.138f, 0.081f);

        surfaces.addGrid(car.cladding,
                         6,
                         4,
                         {side, 0.f, 0.f},
                         [&](float u, float v)
                         {
                             const auto around = 2.f * pi * u;
                             const auto height = 0.49f * pi * (2.f * v - 1.f);
                             return middle
                                    + carPoint(
                                        0.09f * std::cos(height) * std::cos(around),
                                        0.14f * std::cos(height) * std::sin(around),
                                        0.07f * std::sin(height));
                         });
    }

    void addRoof() const
    {
        const auto roof = [&](float u, float v)
        { return roofPoint(std::lerp(rearTop, frontTop, u), 2.f * v - 1.f); };

        surfaces.addGrid(paint, 5, 6, {0.f, 1.f, 0.f}, roof);

        // Hangs below the foot of a taxi's sign.
        constexpr auto sag = 0.03f;
        surfaces.addGrid(lining,
                         5,
                         6,
                         {0.f, -1.f, 0.f},
                         [&](float u, float v)
                         {
                             const auto middle =
                                 std::sin(pi * u) * (1.f - squared(2.f * v - 1.f));
                             return roof(u, v) - Vec3 {0.f, sag * middle, 0.f};
                         });
    }

    void addCabin() const
    {
        constexpr auto aboveTheUnderbody = 0.36f;
        constexpr auto doorThickness = 0.16f;

        addCabinWell(surfaces,
                     {.rear = rearBase,
                      .front = frontBase,
                      .floor = aboveTheUnderbody,
                      .halfWidthAtFloor = 0.5f * size.width - doorThickness,
                      .sideRim = [this](float forward, float side)
                      { return shoulderPoint(forward, side); },
                      .frontRim = [this](float across)
                      { return shoulderPoint(frontBase, across); },
                      .rearRim = [this](float across)
                      { return shoulderPoint(rearBase, across); }});

        const auto top = 2.f * size.wheelRadius + archClearance + 0.02f;
        const auto inner = 0.5f * size.width - 2.f * wheelInset - 0.1f;
        const auto outer = 0.5f * size.width - 0.06f;

        // Over a wheel, where it reaches into the cabin.
        const auto addHousing = [&](float axle, float side)
        {
            const auto reach = size.wheelRadius + archClearance;
            const auto corner = [&](float along, float out, float up)
            {
                return carPoint(std::lerp(axle - reach, axle + reach, along),
                                side * std::lerp(inner, outer, out),
                                std::lerp(aboveTheUnderbody, top, up));
            };

            surfaces.addGrid(lining,
                             1,
                             1,
                             {-side, 0.f, 0.f},
                             [&](float u, float v) { return corner(u, 0.f, v); });
            surfaces.addGrid(lining,
                             1,
                             1,
                             {0.f, 1.f, 0.f},
                             [&](float u, float v) { return corner(u, v, 1.f); });

            for (auto end: {0.f, 1.f})
                surfaces.addGrid(lining,
                                 1,
                                 1,
                                 carPoint(2.f * end - 1.f, 0.f, 0.f),
                                 [&](float u, float v)
                                 { return corner(end, u, v); });
        };

        for (auto side: {-1.f, 1.f})
            for (auto axle: {rearAxle, frontAxle})
                addHousing(axle, side);
    }

    void addTaxiSign() const
    {
        const auto middle = roofPoint(0.5f * (frontTop + rearTop), 0.f);
        surfaces.addBox(
            taxiSign, middle + Vec3 {0.f, 0.085f, 0.f}, {0.84f, 0.2f, 0.24f});
    }

    // The bumper up to the shoulder, the hood or the boot, and the window.
    void addEnd(float end) const
    {
        const auto outwards = carPoint(end, 0.f, 0.f);
        const auto base = end > 0.f ? frontBase : rearBase;
        const auto top = end > 0.f ? frontTop : rearTop;
        const auto cornerTop = shoulderAt(end * corner);

        surfaces.addGrid(paint,
                         12,
                         6,
                         outwards,
                         [&](float u, float v)
                         {
                             return endPoint(end,
                                             2.f * u - 1.f,
                                             std::lerp(bodyBottom, cornerTop, v));
                         });

        surfaces.addGrid(
            paint,
            4,
            8,
            {0.f, 1.f, 0.f},
            [&](float u, float v)
            {
                const auto across = 2.f * v - 1.f;
                const auto edge = endPoint(end, across, cornerTop);
                const auto side =
                    shoulderPoint(std::lerp(base, end * corner, u), across);
                const auto crown =
                    0.035f * std::sin(u * pi) * (1.f - squared(across));

                return carPoint(std::lerp(base, -edge.z, u), side.x, side.y + crown);
            });

        const auto window = [&](float u, float v)
        { return cabinPoint(base, top, v, 2.f * u - 1.f); };

        surfaces.addGrid(glass, 8, 3, outwards, window);

        for (auto lowest: {0.f, 0.95f})
            surfaces.addGrid(black,
                             8,
                             1,
                             outwards,
                             [&](float u, float v)
                             {
                                 return window(u, lowest + 0.05f * v)
                                        + carPoint(end * proud, 0.f, 0.f);
                             });
    }

    // A level strip across one end, `halfWidth` in shares of the car's.
    void addStrip(const CarFinish& finish,
                  float end,
                  float halfWidth,
                  float bottom,
                  float height,
                  float out,
                  int columns) const
    {
        surfaces.addGrid(finish,
                         columns,
                         1,
                         carPoint(end, 0.f, 0.f),
                         [&](float u, float v)
                         {
                             return endPoint(end,
                                             halfWidth * (2.f * u - 1.f),
                                             bottom + height * v,
                                             out);
                         });
    }

    struct LampPart
    {
        float inner = 0.f;
        float outer = 1.f;
        float bottom = 0.f;
        float top = 1.f;
        float out = 0.f;
    };

    // `area` is that of the lamp on one side.
    void addLampPart(const CarFinish& finish,
                     float end,
                     float side,
                     const HeadLamps& area,
                     float height,
                     const LampPart& part) const
    {
        surfaces.addGrid(finish,
                         4,
                         1,
                         carPoint(end, 0.f, 0.f),
                         [&](float u, float v)
                         {
                             const auto along = std::lerp(part.inner, part.outer, u);
                             const auto across =
                                 std::lerp(area.inner, area.outer, along);
                             const auto up =
                                 area.bottom + 0.06f * along
                                 + height * std::lerp(part.bottom, part.top, v);
                             return endPoint(end, side * across, up, part.out);
                         });
    }

    void addFront() const
    {
        const auto& grille = car.grille;

        const auto addGrille =
            [&](const CarFinish& finish, float from, float to, float out)
        {
            surfaces.addGrid(
                finish,
                6,
                1,
                carPoint(1.f, 0.f, 0.f),
                [&](float u, float v)
                {
                    const auto rise = std::lerp(from, to, v);
                    const auto halfWidth =
                        std::lerp(grille.bottomWidth, grille.topWidth, rise);
                    return endPoint(1.f,
                                    halfWidth * (2.f * u - 1.f),
                                    std::lerp(grille.bottom, grille.top, rise),
                                    out);
                });
        };

        addStrip(black, 1.f, 0.95f, 0.158f, 0.09f, 0.016f, 10);
        addStrip(hollow, 1.f, 0.77f, 0.235f, 0.1f, 0.022f, 6);
        addGrille(hollow, 0.f, 1.f, 0.028f);
        addGrille(chrome, 0.f, 0.07f, 0.04f);
        addGrille(chrome, 0.93f, 1.f, 0.04f);
        addStrip(numberPlate, 1.f, 0.174f, 0.35f, 0.14f, 0.05f, 1);

        constexpr auto lampHeight = 0.13f;

        for (auto side: {-1.f, 1.f})
        {
            const auto& area = car.headLamps;
            addLampPart(lampHousing, 1.f, side, area, lampHeight, {.out = 0.022f});
            addLampPart(headLamp,
                        1.f,
                        side,
                        area,
                        lampHeight,
                        {0.05f, 0.72f, 0.3f, 0.9f, 0.034f});
            addLampPart(indicatorOn(side),
                        1.f,
                        side,
                        area,
                        lampHeight,
                        {0.77f, 0.95f, 0.15f, 0.85f, 0.034f});
        }
    }

    void addRear() const
    {
        const auto isTall = formOf(shell) == CarForm::Suv;
        const auto lampBottom = isTall ? 0.69f : 0.65f;
        const auto trimHeight = isTall ? 0.84f : 0.77f;

        addStrip(black, -1.f, 0.95f, 0.158f, isTall ? 0.2f : 0.13f, 0.016f, 10);
        addStrip(chrome, -1.f, 0.4f, trimHeight, 0.018f, 0.026f, 4);
        addStrip(black, -1.f, 0.278f, 0.516f, 0.186f, 0.016f, 2);
        addStrip(numberPlate, -1.f, 0.174f, 0.535f, 0.147f, 0.03f, 1);

        constexpr auto lampHeight = 0.15f;
        const auto area = HeadLamps {0.449f, 0.968f, lampBottom};

        for (auto side: {-1.f, 1.f})
        {
            addLampPart(
                carTrim(0x650905u), -1.f, side, area, lampHeight, {.out = 0.02f});
            addLampPart(tailLamp,
                        -1.f,
                        side,
                        area,
                        lampHeight,
                        {0.03f, 0.97f, 0.5f, 0.93f, 0.032f});
            addLampPart(indicatorOn(side),
                        -1.f,
                        side,
                        area,
                        lampHeight,
                        {0.4f, 0.95f, 0.08f, 0.42f, 0.032f});
        }
    }

    CarSurfaces& surfaces;
    VehicleShell shell;
    VehicleSize size;
    PassengerCar car;

    // Metres, forward of the middle but for the first.
    float halfLength;
    float corner;
    float frontAxle;
    float rearAxle;
    float frontBase;
    float rearBase;
    float frontTop;
    float rearTop;
};
} // namespace
} // namespace PassengerCarBody

void addPassengerCar(CarSurfaces& surfaces, VehicleShell shell)
{
    PassengerCarBody::PassengerCarBuilder {surfaces, shell}.build();
}
} // namespace blendiny::Render
