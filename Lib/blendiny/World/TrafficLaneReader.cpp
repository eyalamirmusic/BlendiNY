#include "TrafficLaneReader.h"

#include "Angles.h"
#include "JsonFields.h"

#include <stdexcept>

namespace blendiny::World
{
namespace
{
constexpr auto crosstownFlag = 1;
constexpr auto signalFlag = 2;

int readLaneId(const Miro::JSON& value)
{
    auto id = readInt(value);

    if (id <= 0)
        throw std::runtime_error("lane id " + std::to_string(id)
                                 + " is not above zero");

    return id;
}

int readFlags(const Miro::JSON& value)
{
    auto flags = readInt(value);

    if ((flags & ~(crosstownFlag | signalFlag)) != 0)
        throw std::runtime_error("unknown lane flags " + std::to_string(flags));

    return flags;
}

eacp::Vector<PointXZ> readPath(const Miro::JSON& offsets, PointXZ start)
{
    auto numCoordinates = offsets.asArray().size();

    if (numCoordinates == 0 || numCoordinates % 2 != 0)
        throw std::runtime_error("a lane path has " + std::to_string(numCoordinates)
                                 + " coordinates");

    auto path = eacp::Vector<PointXZ> {};
    path.reserve(1 + numCoordinates / 2);
    path.add(start);

    for (auto index = 0; index < numCoordinates; index += 2)
        path.add(readDecimetreOffset(offsets, index, start));

    return path;
}

float readStallBearing(const Miro::JSON& value)
{
    constexpr auto unitsPerRadian = 1000.f;
    return readFloat(value) / unitsPerRadian;
}

eacp::Vector<ParkingStall> readStalls(const Miro::JSON& array, PointXZ laneStart)
{
    constexpr auto numbersPerStall = 3;
    auto numNumbers = array.asArray().size();

    if (numNumbers % numbersPerStall != 0)
        throw std::runtime_error("a stall list ends inside a stall");

    auto stalls = eacp::Vector<ParkingStall> {};
    stalls.reserve(numNumbers / numbersPerStall);

    for (auto index = 0; index < numNumbers; index += numbersPerStall)
        stalls.add({readDecimetreOffset(array, index, laneStart),
                    yawFromBearing(readStallBearing(array[index + 2]))});

    return stalls;
}
} // namespace

TrafficLane readTrafficLane(const Miro::JSON& row)
{
    requireLength(row, 10, "a traffic lane row");

    auto start = PointXZ {readFloat(row[0]), readFloat(row[1])};
    auto flags = readFlags(row[4]);

    auto lane = TrafficLane {};
    lane.id = readLaneId(row[2]);
    lane.next = readOptionalId(row[3]);
    lane.isCrosstown = (flags & crosstownFlag) != 0;
    lane.hasSignal = (flags & signalFlag) != 0;
    lane.stopDistance = readDecimetresAsMetres(row[5]);
    lane.speed = readFloat(row[6]) / 10.f;
    lane.path = readPath(row[7], start);
    lane.stalls = readStalls(row[8], start);
    lane.node = readOptionalId(row[9]);
    return lane;
}
} // namespace blendiny::World
