#include "StreetSegmentReader.h"

#include "JsonFields.h"

#include <stdexcept>

namespace blendiny::World
{
namespace
{
int readStreetIndex(const Miro::JSON& value)
{
    auto street = readInt(value);

    if (street < 0)
        throw std::runtime_error("street index " + std::to_string(street)
                                 + " is negative");

    return street;
}

RoadClass readRoadClass(const Miro::JSON& value)
{
    constexpr auto unusedCode = 5;
    auto code = readInt(value);

    if (code < (int) RoadClass::Street || code > (int) RoadClass::Alley
        || code == unusedCode)
        throw std::runtime_error("unknown road class " + std::to_string(code));

    return (RoadClass) code;
}

TravelDirection readTravelDirection(const Miro::JSON& value)
{
    switch (auto code = readInt(value))
    {
        case 0:
            return TravelDirection::BothWays;
        case 1:
            return TravelDirection::StartToEnd;
        case -1:
            return TravelDirection::EndToStart;
        default:
            throw std::runtime_error("unknown travel direction "
                                     + std::to_string(code));
    }
}
} // namespace

StreetSegment readStreetSegment(const Miro::JSON& row)
{
    requireLength(row, 8, "a street row");

    auto segment = StreetSegment {};
    segment.start = readDecimetreOffset(row, 0, {});
    segment.end = readDecimetreOffset(row, 2, {});
    segment.street = readStreetIndex(row[4]);
    segment.halfWidth = readDecimetresAsMetres(row[5]);
    segment.roadClass = readRoadClass(row[6]);
    segment.direction = readTravelDirection(row[7]);
    return segment;
}
} // namespace blendiny::World
