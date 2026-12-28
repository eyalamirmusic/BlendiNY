// Ported from Manhattan's districts/sohoTraffic.js, Copyright (c) 2026 Blendi, under
// the MIT License. See THIRD_PARTY.md.

#include "SohoStalls.h"

#include "Angles.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace blendiny::World
{
namespace
{
using StallShell = std::optional<int>;

constexpr auto vanShell = 5;
constexpr auto boxTruckShell = 6;
constexpr auto parcelTruckShell = 12;
constexpr auto loadingTruckShell = 13;

struct ParkingRows
{
    double streetZ = 0.0;

    // From the middle of the street to that of its parked cars.
    double toNorthRow = 0.0;
    double toSouthRow = 0.0;
};

// From north to south. Bicycle lanes run between the kerb and two of the rows.
constexpr auto rowsOfCrossStreets = std::array {ParkingRows {-315.0, 2.4, 4.44},
                                                ParkingRows {-154.0, 4.44, 4.44},
                                                ParkingRows {10.0, 5.44, 5.44},
                                                ParkingRows {135.0, 4.44, 2.4}};

class SohoStalls
{
public:
    explicit SohoStalls(eacp::Vector<TrafficLane>& lanesToFill)
        : lanes(lanesToFill)
    {
    }

    void addAlongCrossStreets()
    {
        for (auto street = 0; street < (int) rowsOfCrossStreets.size(); ++street)
            for (auto side: {-1, 1})
                for (auto block: {westBlock, eastBlock})
                    addAlongBlock(street, side, block);
    }

    void addAlongWestBroadway()
    {
        addWestBroadwayRow(1, 1, {-293, -280, -260, -238, -221, -208, -184});
        addWestBroadwayRow(1, -1, {-281, -259, -245, -236, -207, -191, -176});
        addWestBroadwayRow(2, 1, {-126, -111, -99, -75, -42, -25, -13});
        addWestBroadwayRow(2, -1, {-128, -115, -96, -73, -57, -28});
        addWestBroadwayRow(3, 1, {33, 45, 63, 88, 104});
        addWestBroadwayRow(3, -1, {47, 65, 85, 102, 114});
    }

    void addAlongBroadway()
    {
        addBroadwayRow(1, 1, {-294, -281, -265, -254, -232, -216, -202, -190, -176});
        addBroadwayRow(1, -1, {-247, -231, -219, -205, -187, -174});
        addBroadwayRow(2, 1, {-133, -121, -106, -92, -81, -59, -43, -30, -12});
        addBroadwayRow(2, -1, {-91, -74, -61, -44, -31, -14});
        addBroadwayRow(3, 1, {32, 44, 59, 72, 89, 100, 111});
        addBroadwayRow(3, -1, {33, 51, 72, 85, 102, 115});
    }

private:
    static constexpr auto grandStreet = 3;

    static constexpr auto westBlock = 1;
    static constexpr auto eastBlock = 4;

    static constexpr auto north = 0.0;
    static constexpr auto east = (double) quarterTurn;
    static constexpr auto south = (double) halfTurn;

    // `side` is 1 south or east of the street's middle, and -1 across from there.
    void addAlongBlock(int street, int side, int block)
    {
        auto& [streetZ, toNorthRow, toSouthRow] =
            rowsOfCrossStreets[(std::size_t) street];
        auto toRow = side > 0 ? toSouthRow : toNorthRow;
        auto direction = street % 2 == 1 ? east : -east;
        auto stalls = block == eastBlock
                          ? eacp::Vector<double> {91.7, 104.7, 116.2, 129.8, 139.36}
                          : eacp::Vector<double> {-130.6, -118.4, -105.7, -93.2};

        for (auto index = 0; index < stalls.size(); ++index)
        {
            auto seed = 37 * street + 13 * index + 27 * block + side;
            auto x = stalls[index];
            auto isBeforeBroadway = street == grandStreet && side > 0 && x > 125.0;

            if (seed % 7 < 2 || isBeforeBroadway)
                continue;

            auto isVan = seed % 12 == 2 && street != grandStreet;

            add(93000 + 10 * street + block,
                x + 0.91 * std::sin(seed),
                streetZ + side * (toRow + 0.063 * std::cos(seed * 3)),
                direction + 0.012 * std::sin(seed),
                isVan ? StallShell {vanShell} : StallShell {});
        }
    }

    // `block` is 1 from Prince Street, 2 from Spring Street and 3 from Broome Street.
    void addWestBroadwayRow(int block, int side, const eacp::Vector<int>& stalls)
    {
        auto isSouthbound = side < 0;
        auto lane = isSouthbound ? 93200 + block : 93104 - block;

        for (auto index = 0; index < stalls.size(); ++index)
        {
            auto seed = 51 * block + 23 * index + side;
            auto z = (double) stalls[index];

            add(lane,
                -150.0 + side * (7.441 + 0.085 * std::cos(seed)),
                z + 0.4 * std::sin(seed),
                (isSouthbound ? south : north) + 0.017 * std::cos(z),
                westBroadwayShell(seed));
        }
    }

    static StallShell westBroadwayShell(int seed)
    {
        if (seed % 21 == 1)
            return parcelTruckShell;

        return seed % 11 == 7 ? StallShell {vanShell} : StallShell {};
    }

    void addBroadwayRow(int block, int side, const eacp::Vector<int>& stalls)
    {
        for (auto index = 0; index < stalls.size(); ++index)
        {
            auto z = (double) stalls[index];

            add(93800 + block,
                160.0 + side * (7.494 + 0.081 * std::cos(z)),
                z + 0.6 * std::sin(z),
                south + 0.012 * std::sin(z),
                broadwayShell(stalls[index], (block * 3 + side + 7 * index) % 16));
        }
    }

    static StallShell broadwayShell(int z, int code)
    {
        if (z == -231 || z == -92 || z == 89)
            return loadingTruckShell;

        switch (code)
        {
            case 4:
                return parcelTruckShell;
            case 6:
            case 9:
                return vanShell;
            case 12:
                return boxTruckShell;
            default:
                return {};
        }
    }

    void add(int laneId, double x, double z, double bearing, StallShell shell)
    {
        auto lane = std::ranges::find(lanes, laneId, &TrafficLane::id);

        if (lane != lanes.end())
            lane->stalls.add(
                {{(float) x, (float) z}, yawFromBearing((float) bearing), shell});
    }

    eacp::Vector<TrafficLane>& lanes;
};
} // namespace

void addSohoStalls(eacp::Vector<TrafficLane>& lanes)
{
    auto stalls = SohoStalls {lanes};
    stalls.addAlongCrossStreets();
    stalls.addAlongWestBroadway();
    stalls.addAlongBroadway();
}
} // namespace blendiny::World
