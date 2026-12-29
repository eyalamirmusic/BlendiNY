// The bodies' proportions and curves are ported from Manhattan's parts/cars.js,
// Copyright (c) 2026 Blendi, under the MIT License. See THIRD_PARTY.md.

#include "CarBodywork.h"
#include "CarDetail.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blendiny::Render
{
using Traffic::VehicleShell;
using Traffic::VehicleSize;

namespace TruckBody
{
namespace
{
using CarFinishes::black;
using CarFinishes::glass;
using CarFinishes::headLamp;
using CarFinishes::hollow;
using CarFinishes::indicatorOn;
using CarFinishes::lampHousing;
using CarFinishes::lining;
using CarFinishes::mirror;
using CarFinishes::numberPlate;
using CarFinishes::openDoor;
using CarFinishes::paint;
using CarFinishes::steel;
using CarFinishes::tailLamp;

constexpr auto pi = std::numbers::pi_v<float>;
constexpr auto wheelInset = 0.16f;
constexpr auto archClearance = 0.06f;
constexpr auto flangeWidth = 0.046f;
constexpr auto darkPlastic = carTrim(0x34373au);
constexpr auto closedDoor = carTrim(0xa2a5a6u);
constexpr auto dullRed = carTrim(0x650905u);

// In front of the surface below, so that both can be told apart far away.
constexpr auto proud = 0.012f;

float squared(float value)
{
    return value * value;
}

// 1 in the middle, 0 at both sides and flat until close to them.
float flatInTheMiddle(float across, float power)
{
    return 1.f - std::pow(std::abs(across), power);
}

// Two upright lamps at the rear on each side of a flat face at `rear`.
void addRearLamps(CarSurfaces& surfaces, float rear, float right, float up)
{
    for (auto side: {-1.f, 1.f})
    {
        surfaces.addBox(tailLamp,
                        carPoint(rear - 0.02f, side * right, up),
                        {0.15f, 0.17f, 0.05f});
        surfaces.addBox(indicatorOn(side),
                        carPoint(rear - 0.02f, side * right, up + 0.17f),
                        {0.15f, 0.12f, 0.05f});
    }
}

// The front of a van, a box truck and a school bus is the same. What follows behind
// it differs. `forward` counts from the vehicle's middle, and `across` goes from -1
// at the left side to 1 at the right.
class TruckOrVanBuilder
{
public:
    TruckOrVanBuilder(CarSurfaces& target, VehicleShell shellToBuild)
        : surfaces(target)
        , shell(shellToBuild)
        , form(formOf(shellToBuild))
        , size(Traffic::sizeOf(shellToBuild))
        , halfLength(0.5f * size.length)
        , halfWidth(0.5f * size.width)
        , frontAxle(-axlesOf(shellToBuild).frontZ)
        , rearAxle(-axlesOf(shellToBuild).rearZ)
        , nose(halfLength - 0.932f)
        , edge(halfLength - 0.271f)
        , cabRear(halfLength - 2.42f)
        , tail(isVan() ? 0.155f - halfLength : cabRear)
        , roofFront(halfLength - 1.517f)
        , roofStart(roofFront - 0.347f)
        , cornice((isVan() ? size.height : truckCabHeight) - 0.124f)
    {
    }

    void build()
    {
        addNose();
        addBrow();
        addCab();

        // A bus body covers them.
        if (form != CarForm::SchoolBus)
        {
            addCabRoof();
            addCabRear();
            addPartition();
        }

        for (auto side: {-1.f, 1.f})
        {
            addFlank(side);
            addMirror(side);
        }

        if (form == CarForm::BoxTruck)
            addBox();

        if (form == CarForm::SchoolBus)
            addBusBody();

        if (isVan())
            addVanRear();

        addCarWheels(surfaces, shell, wheelInset);
    }

private:
    static constexpr auto truckCabHeight = 2.48f;
    static constexpr auto bodyBottom = 0.249f;
    static constexpr auto hoodHeight = 1.229f;
    static constexpr auto header = 2.122f;

    bool isVan() const { return form == CarForm::Van; }

    // Above the wheel arches.
    float cabinFloor() const { return form == CarForm::SchoolBus ? 0.95f : 0.86f; }

    float halfWidthAt(float forward, float up) const
    {
        const auto rise = std::max(0.f, up - hoodHeight) / (cornice - hoodHeight);
        const auto along = std::max(0.f, (forward - nose) / (edge - nose));

        return halfWidth - (isVan() ? 0.023f : 0.062f) - 0.08f * squared(rise)
               - 0.055f * squared(along) + 0.012f * std::sin((up - 0.45f) * 3.61f)
               - 0.025f * squared(std::max(0.f, (0.564f - up) * 4.f));
    }

    CarFlank flankOn(float side) const
    {
        return {surfaces,
                [this](float forward, float up) { return halfWidthAt(forward, up); },
                side};
    }

    float hoodAt(float forward) const
    {
        const auto along = std::max(0.f, (forward - nose) / (edge - nose));
        return hoodHeight - 0.186f * std::pow(along, 1.71f);
    }

    Vec3 frontPoint(float across, float up, float out = 0.f) const
    {
        const auto rounding = 0.271f
                              * (0.276f * squared(across)
                                 + 0.724f * (1.f - flatInTheMiddle(across, 8.f)));
        const auto lean = (1.f - squared(across))
                          * (0.45f * std::max(0.f, up - 0.787f)
                             + 0.42f * std::max(0.f, 0.37f - up));

        return carPoint(
            halfLength - rounding - lean + out, across * halfWidthAt(edge, up), up);
    }

    Vec3 windscreenPoint(float share, float across) const
    {
        const auto camber = 1.f - squared(across);
        const auto swell = std::sin(share * pi);
        const auto up =
            std::lerp(hoodHeight + 0.038f * camber, header + 0.048f * camber, share)
            + 0.012f * swell * camber;
        const auto forward =
            std::lerp(nose + 0.101f * camber, roofFront + 0.064f * camber, share)
            + 0.04f * swell;

        return carPoint(forward, across * halfWidthAt(forward, up), up);
    }

    // From the top of the windscreen to the cornice.
    Vec3 browPoint(float share, float across) const
    {
        const auto start = windscreenPoint(1.f, across);
        const auto swell = std::sin(share * pi);
        const auto up =
            std::lerp(start.y, cornice + 0.024f * (1.f - squared(across)), share);

        return carPoint(
            std::lerp(-start.z, roofFront - 0.227f, share) + 0.05f * swell,
            across * halfWidthAt(roofFront, std::lerp(header, cornice, share)),
            up + 0.026f * swell);
    }

    Vec3 roofPoint(float forward, float across) const
    {
        return carPoint(forward,
                        across * halfWidthAt(forward, cornice),
                        cornice + 0.024f * (1.f - squared(across))
                            + 0.105f * flatInTheMiddle(across, 16.f));
    }

    Vec3 rearPoint(float across, float up, float out = 0.f) const
    {
        const auto rounding = isVan() ? 0.155f * flatInTheMiddle(across, 8.f) : 0.f;

        return carPoint(tail - rounding - out, across * halfWidthAt(tail, up), up);
    }

    void addFrontPart(const CarFinish& finish,
                      int columns,
                      int rows,
                      const CarSurfaces::Surface& surface) const
    {
        surfaces.addGrid(finish, columns, rows, carPoint(1.f, 0.f, 0.f), surface);
    }

    // `halfWidth` is a share of the vehicle's.
    void addFrontStrip(const CarFinish& finish,
                       float bottomHalfWidth,
                       float topHalfWidth,
                       float bottom,
                       float top,
                       float out,
                       int columns) const
    {
        addFrontPart(finish,
                     columns,
                     1,
                     [&](float u, float v)
                     {
                         return frontPoint(
                             (2.f * u - 1.f)
                                 * std::lerp(bottomHalfWidth, topHalfWidth, v),
                             std::lerp(bottom, top, v),
                             out);
                     });
    }

    void addNose() const
    {
        const auto isBus = form == CarForm::SchoolBus;
        const auto bumper = isBus ? black : darkPlastic;
        const auto hoodEnd = hoodAt(edge);

        addFrontPart(paint,
                     14,
                     5,
                     [&](float u, float v)
                     {
                         const auto across = 2.f * u - 1.f;
                         const auto top = hoodEnd + 0.026f * (1.f - squared(across));
                         return frontPoint(across, std::lerp(bodyBottom, top, v));
                     });

        surfaces.addGrid(
            paint,
            4,
            12,
            {0.f, 1.f, 0.f},
            [&](float u, float v)
            {
                const auto across = 2.f * v - 1.f;
                const auto camber = 1.f - squared(across);
                const auto start = windscreenPoint(0.f, across);
                const auto end = frontPoint(across, hoodEnd + 0.026f * camber);
                const auto along = std::lerp(nose, edge, u);
                const auto up = hoodAt(along);

                return carPoint(-std::lerp(start.z, end.z, u),
                                across * halfWidthAt(along, up),
                                up + std::lerp(0.038f, 0.026f, u) * camber);
            });

        addFrontPart(glass,
                     10,
                     4,
                     [&](float u, float v)
                     { return windscreenPoint(v, 2.f * u - 1.f); });

        // Where the front starts to curve back.
        constexpr auto bumperEdge = 0.37f;

        addFrontStrip(bumper, 1.f, 1.f, 0.244f, bumperEdge, 0.017f, 12);
        addFrontStrip(bumper, 1.f, 1.f, bumperEdge, 0.545f, 0.017f, 12);
        addFrontStrip(hollow, 0.455f, 0.541f, 0.296f, 0.424f, 0.04f, 6);
        addFrontStrip(hollow, 0.539f, 0.63f, 0.562f, 0.965f, 0.04f, 6);

        constexpr auto numBars = 4;

        for (auto bar = 0; bar < numBars; ++bar)
        {
            const auto up = 0.61f + 0.09f * (float) bar;
            addFrontStrip(isBus ? darkPlastic : steel,
                          0.55f,
                          0.55f,
                          up,
                          up + 0.022f,
                          0.055f,
                          3);
        }

        addFrontStrip(numberPlate, 0.15f, 0.15f, 0.36f, 0.5f, 0.05f, 1);

        for (auto side: {-1.f, 1.f})
        {
            const auto addLamp =
                [&](const CarFinish& finish, float inner, float outer, float out)
            {
                addFrontPart(finish,
                             4,
                             1,
                             [&](float u, float v)
                             {
                                 const auto along = std::lerp(inner, outer, u);
                                 const auto across = std::lerp(0.64f, 0.97f, along);
                                 const auto margin =
                                     finish.part == CarPart::Trim ? 0.f : 0.035f;
                                 const auto up =
                                     std::lerp(0.69f + margin, 0.93f - margin, v);
                                 return frontPoint(side * across, up, out);
                             });
            };

            addLamp(isBus ? black : lampHousing, 0.f, 1.f, 0.025f);
            addLamp(headLamp, 0.08f, 0.7f, 0.037f);
            addLamp(indicatorOn(side), 0.76f, 0.96f, 0.037f);
        }

        surfaces.addBox(hollow,
                        carPoint(0.f, 0.f, 0.47f),
                        {isVan() ? 1.33f : 0.9f, 0.38f, 2.f * halfLength - 0.5f});
    }

    void addBrow() const
    {
        const auto brow = [&](float u, float v)
        { return browPoint(v, 2.f * u - 1.f); };
        const auto behindBrow = [&](float u, float v)
        {
            const auto across = 2.f * v - 1.f;
            const auto from = browPoint(1.f, across);
            return from + (roofPoint(roofStart, across) - from) * u;
        };

        addFrontPart(paint, 10, 3, brow);
        surfaces.addGrid(lining, 10, 3, carPoint(-1.f, 0.f, 0.f), brow);
        surfaces.addGrid(paint, 2, 14, {0.f, 1.f, 0.f}, behindBrow);
        surfaces.addGrid(lining, 2, 14, {0.f, -1.f, 0.f}, behindBrow);
    }

    // Inside, behind the driver.
    float cabHalfWidthAt(float up) const
    {
        constexpr auto doorThickness = 0.2f;

        if (up >= hoodHeight)
            return halfWidthAt(cabRear, up);

        return std::lerp(halfWidth - doorThickness,
                         halfWidthAt(cabRear, hoodHeight),
                         (up - cabinFloor()) / (hoodHeight - cabinFloor()));
    }

    // The inside of the cab below its windows.
    void addCab() const
    {
        addCabinWell(surfaces,
                     {.rear = cabRear,
                      .front = nose,
                      .floor = cabinFloor(),
                      .halfWidthAtFloor = cabHalfWidthAt(cabinFloor()),
                      .sideRim = [this](float forward, float side)
                      { return flankOn(side).at(forward, hoodHeight); },
                      .frontRim = [this](float across)
                      { return windscreenPoint(0.f, across); }});
    }

    // The wall behind the driver, and the cab's ceiling.
    void addPartition() const
    {
        surfaces.addGrid(lining,
                         14,
                         4,
                         carPoint(1.f, 0.f, 0.f),
                         [&](float u, float v)
                         {
                             const auto across = 2.f * u - 1.f;
                             const auto up = std::lerp(
                                 cabinFloor(), roofPoint(cabRear, across).y, v);
                             constexpr auto beforeTheSidesEnd = 0.01f;
                             return carPoint(cabRear + beforeTheSidesEnd,
                                             across * halfWidthAt(cabRear, up),
                                             up);
                         });

        surfaces.addGrid(
            lining,
            1,
            14,
            {0.f, -1.f, 0.f},
            [&](float u, float v)
            { return roofPoint(std::lerp(cabRear, roofStart, u), 2.f * v - 1.f); });
    }

    void addCabRoof() const
    {
        surfaces.addGrid(paint,
                         2,
                         14,
                         {0.f, 1.f, 0.f},
                         [&](float u, float v)
                         {
                             const auto across = 2.f * v - 1.f;
                             const auto rear = rearPoint(across, cornice);
                             auto point =
                                 roofPoint(std::lerp(roofStart, tail, u), across);
                             point.z = std::lerp(-roofStart, rear.z, u);
                             return point;
                         });
    }

    void addCabRear() const
    {
        surfaces.addGrid(paint,
                         14,
                         5,
                         carPoint(-1.f, 0.f, 0.f),
                         [&](float u, float v)
                         {
                             const auto across = 2.f * u - 1.f;
                             const auto bottom = isVan() ? 0.391f : bodyBottom;
                             return rearPoint(
                                 across,
                                 std::lerp(bottom, roofPoint(tail, across).y, v));
                         });
    }

    void addFlank(float side) const
    {
        const auto flank = flankOn(side);
        const auto archRadius = size.wheelRadius + archClearance;
        const auto hood = [this](float forward) { return hoodAt(forward); };

        const auto addLowerPanel = [&](float from, float to, int columns)
        {
            flank.addGrid(paint,
                          columns,
                          5,
                          [&](float u, float v)
                          {
                              const auto forward = std::lerp(from, to, u);
                              return flank.at(
                                  forward,
                                  std::lerp(bodyBottom, hoodAt(forward), v));
                          });
        };

        const auto addArch = [&](float axle)
        {
            flank.addWheelArch({.axle = axle,
                                .wheelRadius = size.wheelRadius,
                                .radius = archRadius,
                                .bottom = bodyBottom,
                                .flange = darkPlastic,
                                .flangeWidth = flangeWidth},
                               hood);
        };

        addLowerPanel(frontAxle + archRadius, edge, 2);
        addArch(frontAxle);

        if (isVan())
        {
            addLowerPanel(rearAxle + archRadius, frontAxle - archRadius, 5);
            addArch(rearAxle);
            addLowerPanel(tail, rearAxle - archRadius, 2);
        }
        else
        {
            addLowerPanel(tail, frontAxle - archRadius, 2);
        }

        // Up to a front edge that follows the windscreen and the brow.
        const auto addUpperPanel = [&](const CarFinish& finish,
                                       int columns,
                                       int rows,
                                       float rear,
                                       float beforeFront,
                                       float out,
                                       const std::function<Vec3(float)>& frontEdge)
        {
            flank.addGrid(finish,
                          columns,
                          rows,
                          [&](float u, float v)
                          {
                              const auto front = frontEdge(v);
                              const auto forward =
                                  std::lerp(rear, -front.z - beforeFront, u);
                              return flank.at(forward, front.y, out);
                          });
        };

        const auto besideBrow = [&](float rear)
        {
            return [&, rear](float u, float v)
            {
                const auto front = browPoint(v, side);
                return flank.at(std::lerp(rear, -front.z, u), front.y);
            };
        };

        flank.addGrid(paint, 5, 3, besideBrow(tail));
        flank.addLining(1, 3, besideBrow(cabRear));

        constexpr auto windowBottom = 0.09f;
        constexpr auto windowTop = 0.92f;
        constexpr auto windowFront = 0.1f;
        constexpr auto frameProud = 0.006f;
        const auto windowRear = cabRear + (isVan() ? 0.35f : 0.18f);

        constexpr auto overlap = 0.01f;

        // From the distance forward of the windscreen's edge at the same height.
        using Edge = std::function<float(float)>;
        const auto fixedAt = [](float forward)
        { return Edge {[=](float) { return forward; }}; };
        const auto beforeWindscreen = [](float distance)
        { return Edge {[=](float edge) { return edge - distance; }}; };

        // `bottom` and `top` are shares of the way up the windscreen.
        struct Piece
        {
            float bottom = 0.f;
            float top = 1.f;
            int rows = 1;
            Edge rear;
            Edge front;
        };

        const auto surfaceOf = [&](const Piece& piece, float out = 0.f)
        {
            return [&, out](float u, float v)
            {
                const auto edge =
                    windscreenPoint(std::lerp(piece.bottom, piece.top, v), side);
                const auto forward =
                    std::lerp(piece.rear(-edge.z), piece.front(-edge.z), u);
                return flank.at(forward, edge.y, out);
            };
        };

        const auto window = Piece {.bottom = windowBottom,
                                   .top = windowTop,
                                   .rows = 3,
                                   .rear = fixedAt(windowRear),
                                   .front = beforeWindscreen(windowFront)};
        flank.addGrid(glass, 3, window.rows, surfaceOf(window, frameProud));

        const auto addWall = [&](const Piece& piece)
        {
            flank.addGrid(paint, 1, piece.rows, surfaceOf(piece));
            flank.addLining(1, piece.rows, surfaceOf(piece));
        };

        auto behindWindow =
            Piece {.rows = 4, .rear = fixedAt(tail), .front = fixedAt(windowRear)};
        flank.addGrid(paint, 4, behindWindow.rows, surfaceOf(behindWindow));
        behindWindow.rear = fixedAt(cabRear);
        behindWindow.front = fixedAt(windowRear + 2.f * overlap);
        flank.addLining(1, behindWindow.rows, surfaceOf(behindWindow));

        addWall({.rows = 4,
                 .rear = beforeWindscreen(windowFront),
                 .front = beforeWindscreen(0.f)});

        for (const auto& [bottom, top]:
             {std::pair {0.f, windowBottom}, std::pair {windowTop, 1.f}})
            addWall({.bottom = bottom,
                     .top = top,
                     .rear = fixedAt(windowRear - overlap),
                     .front = beforeWindscreen(windowFront - overlap)});

        const auto addFrame = [&](const Piece& piece)
        { flank.addGrid(black, 1, piece.rows, surfaceOf(piece, frameProud)); };

        constexpr auto frameBottom = 0.03f;
        constexpr auto frameTop = 0.97f;

        addFrame({frameBottom,
                  frameTop,
                  3,
                  fixedAt(windowRear - 0.05f),
                  fixedAt(windowRear)});
        addFrame({frameBottom,
                  frameTop,
                  3,
                  beforeWindscreen(windowFront),
                  beforeWindscreen(0.05f)});
        addFrame({frameBottom, windowBottom, 1, window.rear, window.front});
        addFrame({windowTop, frameTop, 1, window.rear, window.front});

        const auto addUpright = [&](float forward)
        {
            flank.addGrid(black,
                          1,
                          5,
                          [&](float u, float v)
                          {
                              return flank.at(forward + 0.014f * u,
                                              std::lerp(0.36f, 2.2f, v),
                                              0.008f);
                          });
        };

        addUpright(cabRear + (isVan() ? 0.26f : 0.08f));

        surfaces.addBox(
            black, flank.at(cabRear + 0.45f, 1.1f), {0.06f, 0.05f, 0.22f});

        if (!isVan())
            return;

        addUpright(cabRear - 1.15f);
        flank.addGrid(darkPlastic,
                      6,
                      1,
                      [&](float u, float v)
                      {
                          return flank.at(std::lerp(rearAxle + archRadius + 0.05f,
                                                    frontAxle - archRadius - 0.05f,
                                                    u),
                                          0.6f + 0.1f * v,
                                          0.018f);
                      });
    }

    void addMirror(float side) const
    {
        const auto place = carPoint(nose - 0.2f, side * (halfWidth + 0.13f), 1.5f);
        surfaces.addBox(black, place, {0.2f, 0.32f, 0.12f});
        surfaces.addBox(
            black, place + Vec3 {side * -0.14f, -0.1f, 0.f}, {0.2f, 0.05f, 0.06f});
        surfaces.addBox(
            mirror, place + Vec3 {0.f, 0.f, 0.055f}, {0.16f, 0.27f, 0.03f});
    }

    void addRearPart(const CarFinish& finish,
                     const Vec3& from,
                     const Vec3& to,
                     float out) const
    {
        surfaces.addGrid(finish,
                         3,
                         1,
                         carPoint(-1.f, 0.f, 0.f),
                         [&](float u, float v)
                         {
                             return rearPoint(std::lerp(from.x, to.x, u),
                                              std::lerp(from.y, to.y, v),
                                              out);
                         });
    }

    void addVanRear() const
    {
        for (auto side: {-1.f, 1.f})
        {
            const auto across = [&](float share, float up)
            { return Vec3 {side * share, up, 0.f}; };

            addRearPart(black, across(0.07f, 1.33f), across(0.72f, 2.2f), 0.012f);
            addRearPart(glass, across(0.1f, 1.38f), across(0.69f, 2.15f), 0.022f);
            addRearPart(dullRed, across(0.8f, 0.7f), across(0.965f, 1.5f), 0.015f);
            addRearPart(
                tailLamp, across(0.815f, 0.74f), across(0.95f, 1.14f), 0.028f);
            addRearPart(indicatorOn(side),
                        across(0.815f, 1.18f),
                        across(0.95f, 1.42f),
                        0.028f);
        }

        addRearPart(black, {-0.007f, 0.42f, 0.f}, {0.007f, 2.25f, 0.f}, 0.01f);
        addRearPart(numberPlate, {-0.42f, 0.95f, 0.f}, {-0.1f, 1.1f, 0.f}, 0.02f);
        surfaces.addBox(darkPlastic,
                        carPoint(0.08f - halfLength, 0.f, 0.32f),
                        {size.width - 0.06f, 0.2f, 0.18f});
    }

    void addBox() const
    {
        constexpr auto floor = 0.95f;
        constexpr auto railHeight = 0.09f;
        const auto rear = 0.06f - halfLength;
        const auto front = cabRear - 0.06f;
        const auto middle = 0.5f * (front + rear);
        const auto length = front - rear;
        const auto width = 2.f * halfWidth - 0.03f;
        const auto up = 0.5f * (floor + size.height);

        surfaces.addBox(
            paint, carPoint(middle, 0.f, up), {width, size.height - floor, length});

        for (auto rail: {floor + 0.5f * railHeight, size.height - 0.1f})
            surfaces.addBox(steel,
                            carPoint(middle, 0.f, rail),
                            {width + 0.024f, railHeight, length + 0.024f});

        for (auto side: {-1.f, 1.f})
        {
            for (auto end: {rear + 0.03f, front - 0.03f})
                surfaces.addBox(steel,
                                carPoint(end, side * (0.5f * width - 0.02f), up),
                                {0.07f, size.height - floor - 0.05f, 0.09f});

            surfaces.addBox(darkPlastic,
                            carPoint(middle + 0.75f, side * 0.82f, 0.68f),
                            {0.16f, 0.36f, 1.5f});
        }

        const auto isOpen = shell == VehicleShell::LoadingTruck;
        const auto doorHeight = size.height - floor - 0.36f;
        surfaces.addBox(isOpen ? openDoor : closedDoor,
                        carPoint(rear, 0.f, floor + 0.13f + 0.5f * doorHeight),
                        {width - 0.18f, doorHeight, 0.05f});

        surfaces.addBox(darkPlastic,
                        carPoint(rear + 0.12f, 0.f, 0.62f),
                        {width - 0.1f, 0.12f, 0.14f});
        addRearLamps(surfaces, rear + 0.03f, 0.84f, 0.72f);
        surfaces.addBox(numberPlate,
                        carPoint(rear + 0.03f, -0.4f, 0.62f),
                        {0.32f, 0.16f, 0.02f});
    }

    void addBusBody() const
    {
        constexpr auto sill = 1.431f;
        constexpr auto brow = 2.289f;
        constexpr auto numWindows = 7;
        const auto rear = 0.062f - halfLength;
        const auto front = cabRear;
        const auto crest = roofFront + 0.215f;
        const auto halfBody = halfWidth - 0.022f;
        const auto cant = size.height - 0.254f;
        const auto roof = size.height;
        const auto archRadius = size.wheelRadius + 0.096f;
        constexpr auto bottom = 0.367f;

        for (auto side: {-1.f, 1.f})
        {
            const auto flank =
                CarFlank {surfaces, [=](float, float) { return halfBody; }, side};

            const auto addPanel = [&](const CarFinish& finish,
                                      float from,
                                      float to,
                                      float lowest,
                                      float highest,
                                      float out)
            {
                flank.addGrid(finish,
                              1,
                              1,
                              [&](float u, float v)
                              {
                                  return flank.at(std::lerp(from, to, u),
                                                  std::lerp(lowest, highest, v),
                                                  out);
                              });
            };

            addPanel(paint, rear, rearAxle - archRadius, bottom, sill, 0.f);
            addPanel(paint, rearAxle + archRadius, front, bottom, sill, 0.f);
            flank.addWheelArch({.axle = rearAxle,
                                .wheelRadius = size.wheelRadius,
                                .radius = archRadius,
                                .bottom = bottom,
                                .flange = black,
                                .flangeWidth = 0.03f},
                               [=](float) { return sill; });

            const auto addWall =
                [&](float from, float to, float lowest, float highest)
            {
                addPanel(paint, from, to, lowest, highest, 0.f);
                flank.addLining(1,
                                1,
                                [&](float u, float v)
                                {
                                    return flank.at(std::lerp(from, to, u),
                                                    std::lerp(lowest, highest, v));
                                });
            };

            constexpr auto windowBottom = sill + 0.09f;
            constexpr auto windowTop = brow - 0.06f;
            constexpr auto frameBottom = sill + 0.05f;
            constexpr auto frameTop = brow - 0.02f;
            constexpr auto frameProud = 0.006f;
            const auto frameRear = rear + 0.1f;
            const auto frameFront = front - 0.11f;

            addWall(rear, front, sill, windowBottom);
            addWall(rear, front, windowTop, cant);
            addWall(front, crest, brow + 0.052f, cant);
            addPanel(
                black, frameRear, frameFront, frameBottom, windowBottom, frameProud);
            addPanel(black, frameRear, frameFront, windowTop, frameTop, frameProud);

            for (auto stripe: {0.94f, 1.3f, sill - 0.03f, brow + 0.02f})
                addPanel(black, rear, front, stripe, stripe + 0.055f, 0.015f);

            constexpr auto postWidth = 0.08f;
            const auto pitch = (front - rear - 0.24f) / numWindows;
            const auto firstWindow = rear + 0.15f;

            for (auto window = 0; window < numWindows; ++window)
            {
                const auto from = firstWindow + pitch * (float) window;
                addPanel(glass,
                         from,
                         from + pitch - postWidth,
                         windowBottom,
                         windowTop,
                         frameProud);
            }

            for (auto post = 0; post <= numWindows; ++post)
            {
                const auto windowAhead = firstWindow + pitch * (float) post;
                const auto from = post == 0 ? rear : windowAhead - postWidth;
                const auto to = post == numWindows ? front : windowAhead;

                addWall(from, to, windowBottom, windowTop);
                addPanel(black,
                         std::max(from, frameRear),
                         std::min(to, frameFront),
                         windowBottom,
                         windowTop,
                         frameProud);
            }

            const auto footAt = [&](float forward, float share)
            {
                return carPoint(forward,
                                side * std::lerp(halfBody - 0.18f, halfBody, share),
                                std::lerp(cabinFloor(), sill, share));
            };

            flank.addLining(1,
                            1,
                            [&](float u, float v)
                            { return footAt(std::lerp(rear, front, u), v); });

            // Where the cab, which is narrower, meets the body.
            surfaces.addGrid(
                lining,
                1,
                8,
                carPoint(-1.f, 0.f, 0.f),
                [&](float u, float v)
                {
                    const auto up = std::lerp(cabinFloor(), brow + 0.07f, v);
                    constexpr auto overlap = 0.01f;
                    const auto inner = cabHalfWidthAt(up) - overlap;
                    return carPoint(front, side * std::lerp(inner, halfBody, u), up);
                });
        }

        surfaces.addGrid(lining,
                         1,
                         1,
                         {0.f, 1.f, 0.f},
                         [&](float u, float v)
                         {
                             return carPoint(std::lerp(rear, front, u),
                                             (2.f * v - 1.f) * (halfBody - 0.18f),
                                             cabinFloor());
                         });

        const auto roofAt = [=](float across)
        {
            return roof - 0.018f * squared(across)
                   - (roof - cant - 0.018f) * std::pow(std::abs(across), 12.f);
        };

        const auto roofSurface = [&](float u, float v)
        {
            const auto across = 2.f * v - 1.f;
            return carPoint(
                std::lerp(rear, crest, u), across * halfBody, roofAt(across));
        };

        surfaces.addGrid(paint, 1, 14, {0.f, 1.f, 0.f}, roofSurface);
        surfaces.addGrid(lining, 1, 14, {0.f, -1.f, 0.f}, roofSurface);

        const auto addEnd = [&](float end, float forward, float lowest)
        {
            const auto wall = [&](float u, float v)
            {
                const auto across = 2.f * u - 1.f;
                return carPoint(forward,
                                across * halfBody,
                                std::lerp(lowest, roofAt(across), v));
            };

            surfaces.addGrid(paint, 14, 1, carPoint(end, 0.f, 0.f), wall);

            // In front of what sticks through the wall.
            constexpr auto thickness = 0.05f;
            surfaces.addGrid(
                lining,
                14,
                1,
                carPoint(-end, 0.f, 0.f),
                [&](float u, float v)
                { return wall(u, v) - carPoint(end * thickness, 0.f, 0.f); });

            surfaces.addBox(
                dullRed, carPoint(forward, 0.f, cant + 0.03f), {1.6f, 0.13f, 0.03f});

            surfaces.addBox(black,
                            carPoint(forward + end * 0.01f, 0.f, cant + 0.03f),
                            {1.1f, 0.17f, 0.03f});
        };

        addEnd(1.f, crest, brow + 0.052f);
        addEnd(-1.f, rear, bottom);

        // Dark behind the glass, since the rear wall is closed.
        const auto addRearWindow = [&](const Vec3& middle, const Vec3& size)
        {
            surfaces.addBox(hollow, middle, size);
            surfaces.addGrid(glass,
                             1,
                             1,
                             carPoint(-1.f, 0.f, 0.f),
                             [&](float u, float v)
                             {
                                 return middle
                                        + Vec3 {(u - 0.5f) * size.x,
                                                (v - 0.5f) * size.y,
                                                0.5f * size.z + 0.004f};
                             });
        };

        for (auto side: {-1.f, 1.f})
            addRearWindow(carPoint(rear, side * 0.7f, 1.86f), {0.42f, 0.66f, 0.03f});

        surfaces.addBox(black, carPoint(rear, 0.f, 1.45f), {0.9f, 1.62f, 0.02f});
        surfaces.addBox(
            paint, carPoint(rear - 0.005f, 0.f, 1.45f), {0.86f, 1.58f, 0.02f});
        addRearWindow(carPoint(rear - 0.01f, 0.f, 1.86f), {0.66f, 0.62f, 0.03f});
        surfaces.addBox(black,
                        carPoint(rear - 0.03f, 0.f, 0.5f),
                        {2.f * halfBody, 0.24f, 0.14f});
        addRearLamps(surfaces, rear, 0.8f, 1.05f);
    }

    CarSurfaces& surfaces;
    VehicleShell shell;
    CarForm form;
    VehicleSize size;

    // Metres, forward of the middle but for the first two.
    float halfLength;
    float halfWidth;
    float frontAxle;
    float rearAxle;
    float nose;
    float edge;
    float cabRear;

    // Where the part with the driver ends, or the whole van.
    float tail;

    // Of the windscreen's top, and of the flat part behind the brow.
    float roofFront;
    float roofStart;

    // The height where the sides meet the roof.
    float cornice;
};

class ParcelTruckBuilder
{
public:
    ParcelTruckBuilder(CarSurfaces& target, VehicleShell shellToBuild)
        : surfaces(target)
        , shell(shellToBuild)
        , size(Traffic::sizeOf(shellToBuild))
        , halfLength(0.5f * size.length)
        , halfWidth(0.5f * size.width - 0.021f)
        , frontAxle(-axlesOf(shellToBuild).frontZ)
        , rearAxle(-axlesOf(shellToBuild).rearZ)
        , nose(halfLength - 0.086f)
        , rear(0.229f - halfLength)
        , post(frontAxle - 0.121f)
        , brow(post - 0.159f)
        , header(size.height - 0.419f)
    {
    }

    void build()
    {
        addRoofAndWindscreen();
        addNose();

        for (auto side: {-1.f, 1.f})
            addFlank(side);

        addRear();
        addCab();
        surfaces.addBox(hollow,
                        carPoint(-0.08f, 0.f, 0.49f),
                        {1.35f, 0.32f, size.length - 0.61f});
        addCarWheels(surfaces, shell, wheelInset + 0.03f);
    }

private:
    static constexpr auto sill = 1.427f;
    static constexpr auto bodyBottom = 0.423f;
    static constexpr auto noseHalfWidthInset = 0.114f;

    // Of the cab, forward of the middle. The wall is behind the driver.
    static constexpr auto doorRear = 1.14f;
    static constexpr auto partition = 1.f;
    static constexpr auto cabinFloor = 0.95f;

    Vec3 windscreenPoint(float across, float share) const
    {
        const auto camber = 1.f - squared(across);
        return carPoint(std::lerp(post, brow, share) + 0.042f * camber,
                        halfWidth * across,
                        std::lerp(sill, header, share) + 0.014f * camber);
    }

    float roofAt(float across) const
    {
        return size.height - 0.067f * std::pow(std::abs(across), 6.f)
               - 0.016f * squared(across);
    }

    Vec3 hoodPoint(float share, float across) const
    {
        return carPoint(std::lerp(post, nose - 0.048f, share)
                            - 0.05f * squared(across),
                        noseHalfWidthAt(share) * across,
                        sill - 0.23f * share + 0.052f * (1.f - squared(across))
                            + 0.032f * std::sin(pi * share));
    }

    float noseHalfWidthAt(float share) const
    {
        return halfWidth - noseHalfWidthInset * share;
    }

    // The inside, but for what is around its windows.
    void addCab() const
    {
        addCabinWell(surfaces,
                     {.rear = partition,
                      .front = post,
                      .floor = cabinFloor,
                      .halfWidthAtFloor = halfWidth - 0.1f,
                      .sideRim = [this](float forward, float side)
                      { return carPoint(forward, side * halfWidth, sill); },
                      .frontRim = [this](float across)
                      { return windscreenPoint(across, 0.f); }});

        surfaces.addGrid(lining,
                         14,
                         1,
                         carPoint(1.f, 0.f, 0.f),
                         [&](float u, float v)
                         {
                             const auto across = 2.f * u - 1.f;
                             return carPoint(
                                 partition,
                                 across * halfWidth,
                                 std::lerp(cabinFloor, roofAt(across), v));
                         });

        surfaces.addGrid(lining,
                         1,
                         14,
                         {0.f, -1.f, 0.f},
                         [&](float u, float v)
                         {
                             const auto across = 2.f * v - 1.f;
                             return carPoint(std::lerp(partition, brow, u),
                                             across * halfWidth,
                                             roofAt(across));
                         });
    }

    void addRoofAndWindscreen() const
    {
        const auto forwards = carPoint(1.f, 0.f, 0.f);

        surfaces.addGrid(paint,
                         1,
                         14,
                         {0.f, 1.f, 0.f},
                         [&](float u, float v)
                         {
                             const auto across = 2.f * v - 1.f;
                             return carPoint(std::lerp(rear, brow, u),
                                             halfWidth * across,
                                             roofAt(across));
                         });

        const auto aboveWindscreen = [&](float u, float v)
        {
            const auto across = 2.f * u - 1.f;
            const auto from = windscreenPoint(across, 1.f);
            const auto to = carPoint(brow, halfWidth * across, roofAt(across));
            return from + (to - from) * v;
        };

        surfaces.addGrid(paint, 14, 2, forwards, aboveWindscreen);
        surfaces.addGrid(lining, 14, 2, -forwards, aboveWindscreen);

        const auto pane = [&](float u, float v)
        { return windscreenPoint(2.f * u - 1.f, v); };

        surfaces.addGrid(glass, 10, 2, forwards, pane);

        const auto addFrame = [&](float left, float right, float low, float high)
        {
            surfaces.addGrid(black,
                             8,
                             1,
                             forwards,
                             [&](float u, float v)
                             {
                                 return pane(std::lerp(left, right, u),
                                             std::lerp(low, high, v))
                                        + carPoint(proud, 0.f, 0.f);
                             });
        };

        addFrame(0.f, 1.f, 0.f, 0.05f);
        addFrame(0.f, 1.f, 0.95f, 1.f);
        addFrame(0.49f, 0.51f, 0.05f, 0.95f);
        addFrame(0.f, 0.025f, 0.05f, 0.95f);
        addFrame(0.975f, 1.f, 0.05f, 0.95f);
    }

    void addNose() const
    {
        const auto forwards = carPoint(1.f, 0.f, 0.f);

        surfaces.addGrid(paint,
                         4,
                         10,
                         {0.f, 1.f, 0.f},
                         [&](float u, float v)
                         { return hoodPoint(u, 2.f * v - 1.f); });

        surfaces.addGrid(paint,
                         10,
                         2,
                         forwards,
                         [&](float u, float v)
                         {
                             const auto across = 2.f * u - 1.f;
                             const auto top = hoodPoint(1.f, across);
                             const auto bottom =
                                 carPoint(nose - 0.063f * squared(across),
                                          noseHalfWidthAt(1.f) * across,
                                          bodyBottom);
                             return bottom + (top - bottom) * v;
                         });

        surfaces.addBox(darkPlastic,
                        carPoint(nose + 0.013f, 0.f, 0.424f),
                        {size.width - 0.134f, 0.228f, 0.17f});
        surfaces.addBox(
            hollow, carPoint(nose - 0.03f, 0.f, 0.9f), {1.12f, 0.55f, 0.1f});

        constexpr auto numBars = 5;

        for (auto bar = 0; bar < numBars; ++bar)
            surfaces.addBox(steel,
                            carPoint(nose + 0.02f, 0.f, 0.7f + 0.1f * (float) bar),
                            {1.09f, 0.03f, 0.03f});

        surfaces.addBox(
            numberPlate, carPoint(nose + 0.105f, 0.f, 0.43f), {0.32f, 0.15f, 0.01f});

        for (auto side: {-1.f, 1.f})
        {
            const auto lampAt = [&](float out, float up)
            { return carPoint(nose + out, side * 0.753f, up); };

            surfaces.addBox(black, lampAt(-0.06f, 0.85f), {0.3f, 0.45f, 0.15f});
            surfaces.addBox(headLamp, lampAt(0.02f, 0.89f), {0.21f, 0.18f, 0.03f});
            surfaces.addBox(
                indicatorOn(side), lampAt(0.02f, 0.71f), {0.2f, 0.07f, 0.03f});
        }
    }

    void addFlank(float side) const
    {
        const auto archRadius = size.wheelRadius + 0.082f;
        const auto flank =
            CarFlank {surfaces,
                      [this](float forward, float)
                      {
                          const auto share =
                              (forward - post) / (nose - 0.048f - post);
                          return noseHalfWidthAt(std::clamp(share, 0.f, 1.f));
                      },
                      side};

        const auto addPanel = [&](const CarFinish& finish,
                                  float from,
                                  float to,
                                  float low,
                                  float high,
                                  float out)
        {
            flank.addGrid(finish,
                          2,
                          1,
                          [&](float u, float v)
                          {
                              return flank.at(std::lerp(from, to, u),
                                              std::lerp(low, high, v),
                                              out);
                          });
        };

        constexpr auto lowerTop = 0.907f;
        const auto noseEnd = nose - 0.098f;
        const auto roofEdge = roofAt(1.f);

        for (auto axle: {rearAxle, frontAxle})
            flank.addWheelArch({.axle = axle,
                                .wheelRadius = size.wheelRadius,
                                .radius = archRadius,
                                .bottom = bodyBottom,
                                .flange = darkPlastic,
                                .flangeWidth = 0.045f},
                               [](float) { return lowerTop; });

        addPanel(paint, rear, rearAxle - archRadius, bodyBottom, lowerTop, 0.f);
        addPanel(paint,
                 rearAxle + archRadius,
                 frontAxle - archRadius,
                 bodyBottom,
                 lowerTop,
                 0.f);
        addPanel(paint, frontAxle + archRadius, noseEnd, bodyBottom, lowerTop, 0.f);
        addPanel(paint, rear, post, lowerTop, sill, 0.f);

        flank.addGrid(paint,
                      4,
                      1,
                      [&](float u, float v)
                      {
                          const auto top = hoodPoint(u, side);
                          return flank.at(
                              std::lerp(std::lerp(post, noseEnd, u), -top.z, v),
                              std::lerp(lowerTop, top.y, v));
                      });

        // What is painted has a lining.
        const auto addAroundWindow =
            [&](const CarFinish& finish, const CarSurfaces::Surface& surface)
        {
            flank.addGrid(finish, 1, 1, surface);

            if (finish.part == CarPart::Paint)
                flank.addLining(1, 1, surface);
        };

        // Its front edge follows the windscreen.
        const auto addUpper = [&](const CarFinish& finish,
                                  float from,
                                  float beforeFront,
                                  float low,
                                  float high,
                                  float out)
        {
            addAroundWindow(
                finish,
                [&](float u, float v)
                {
                    const auto front =
                        windscreenPoint(side, std::lerp(low, high, v));
                    return flank.at(
                        std::lerp(from, -front.z - beforeFront, u), front.y, out);
                });
        };

        // Parallel to the windscreen on both sides.
        const auto addPost = [&](const CarFinish& finish,
                                 float beforeRear,
                                 float beforeFront,
                                 float low,
                                 float high,
                                 float out)
        {
            addAroundWindow(finish,
                            [&](float u, float v)
                            {
                                const auto front =
                                    windscreenPoint(side, std::lerp(low, high, v));
                                return flank.at(
                                    -front.z - std::lerp(beforeRear, beforeFront, u),
                                    front.y,
                                    out);
                            });
        };

        constexpr auto windowBottom = 0.06f;
        constexpr auto windowTop = 0.94f;
        constexpr auto frameBottom = 0.02f;
        constexpr auto frameTop = 0.98f;
        constexpr auto windowFront = 0.1f;
        constexpr auto frameFront = 0.05f;
        constexpr auto frameProud = 0.008f;
        constexpr auto windowRear = doorRear + 0.11f;
        constexpr auto frameRear = doorRear + 0.05f;

        addPanel(paint, rear, windowRear, sill, header, 0.f);
        addPanel(paint, rear, brow, header, roofEdge, 0.f);

        const auto addInside = [&](float from, float to, float low, float high)
        {
            flank.addLining(1,
                            1,
                            [&](float u, float v)
                            {
                                return flank.at(std::lerp(from, to, u),
                                                std::lerp(low, high, v));
                            });
        };

        addInside(partition, windowRear, sill, header);
        addInside(partition, brow, header, roofEdge);

        addUpper(paint, windowRear, windowFront, 0.f, windowBottom, 0.f);
        addUpper(paint, windowRear, windowFront, windowTop, 1.f, 0.f);
        addPost(paint, windowFront, 0.f, 0.f, 1.f, 0.f);

        addPanel(black,
                 frameRear,
                 windowRear,
                 std::lerp(sill, header, frameBottom),
                 std::lerp(sill, header, frameTop),
                 frameProud);
        addUpper(
            black, windowRear, windowFront, frameBottom, windowBottom, frameProud);
        addUpper(black, windowRear, windowFront, windowTop, frameTop, frameProud);
        addPost(black, windowFront, frameFront, frameBottom, frameTop, frameProud);

        addUpper(
            glass, windowRear, windowFront, windowBottom, windowTop, frameProud);
        addPanel(black, doorRear, doorRear + 0.02f, 0.5f, header, 0.01f);

        addPanel(
            black, rear, brow, size.height - 0.19f, size.height - 0.11f, 0.015f);
        addPanel(carTrim(0xe6aa37u), rear, doorRear, 1.21f, 1.28f, 0.015f);
        addPanel(black, rear, doorRear, 0.89f, 0.975f, 0.02f);

        const auto mirror =
            carPoint(post - 0.1f, side * (halfWidth + 0.17f), 2.014f);
        surfaces.addBox(black, mirror, {0.2f, 0.42f, 0.09f});
        surfaces.addBox(black,
                        mirror + Vec3 {side * -0.12f, 0.f, -0.01f},
                        {0.16f, 0.05f, 0.05f});
    }

    void addRear() const
    {
        surfaces.addGrid(paint,
                         14,
                         1,
                         carPoint(-1.f, 0.f, 0.f),
                         [&](float u, float v)
                         {
                             const auto across = 2.f * u - 1.f;
                             return carPoint(
                                 rear,
                                 halfWidth * across,
                                 std::lerp(bodyBottom, roofAt(across), v));
                         });

        surfaces.addBox(steel, carPoint(rear, 0.f, 1.8f), {1.55f, 2.1f, 0.05f});

        constexpr auto numSlats = 6;

        for (auto slat = 0; slat < numSlats; ++slat)
            surfaces.addBox(
                darkPlastic,
                carPoint(rear - 0.03f, 0.f, 0.95f + 0.34f * (float) slat),
                {1.53f, 0.015f, 0.012f});

        surfaces.addBox(darkPlastic,
                        carPoint(0.149f - halfLength, 0.f, 0.464f),
                        {size.width - 0.05f, 0.184f, 0.28f});
        surfaces.addBox(numberPlate,
                        carPoint(rear - 0.03f, -0.6f, 0.66f),
                        {0.32f, 0.16f, 0.02f});
        addRearLamps(surfaces, rear, 0.92f, 1.05f);
    }

    CarSurfaces& surfaces;
    VehicleShell shell;
    VehicleSize size;

    // Metres, forward of the middle but for the first two.
    float halfLength;
    float halfWidth;
    float frontAxle;
    float rearAxle;
    float nose;
    float rear;

    // The foot of the windscreen, and its top.
    float post;
    float brow;

    // The height of the windscreen's top.
    float header;
};
} // namespace
} // namespace TruckBody

void addTruckOrVan(CarSurfaces& surfaces, VehicleShell shell)
{
    TruckBody::TruckOrVanBuilder {surfaces, shell}.build();
}

void addParcelTruck(CarSurfaces& surfaces, VehicleShell shell)
{
    TruckBody::ParcelTruckBuilder {surfaces, shell}.build();
}
} // namespace blendiny::Render
