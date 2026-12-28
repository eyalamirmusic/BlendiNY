#include "RoadMarkingReader.h"

#include "Angles.h"
#include "JsonFields.h"

#include <stdexcept>

namespace blendiny::World
{
namespace
{
MarkingType markingTypeFromCode(int code)
{
    constexpr auto unusedCode = 8;

    if (code < (int) MarkingType::Crosswalk || code > (int) MarkingType::SolidLine
        || code == unusedCode)
        throw std::runtime_error("unknown marking type " + std::to_string(code));

    return (MarkingType) code;
}

float readBearing(const Miro::JSON& value)
{
    constexpr auto unitsPerRadian = 10000.f;
    return readFloat(value) / unitsPerRadian;
}

bool readSolidLineIsYellow(const Miro::JSON& value)
{
    auto colour = readInt(value);

    if (colour != 0 && colour != 1)
        throw std::runtime_error("unknown line colour " + std::to_string(colour));

    return colour == 1;
}
} // namespace

RoadMarking readRoadMarking(const Miro::JSON& row)
{
    requireLength(row, 7, "a road marking row");

    auto marking = RoadMarking {};
    marking.centre = {readFloat(row[0]), readFloat(row[1])};
    marking.type = markingTypeFromCode(readInt(row[2]));
    marking.yaw = yawFromBearing(readBearing(row[3]));
    marking.length = readCentimetresAsMetres(row[4]);
    marking.width = readCentimetresAsMetres(row[5]);
    marking.isYellow = marking.type == MarkingType::DoubleYellowLine;

    // Blendi skews towards the bearing's right, which is local -x.
    if (marking.type == MarkingType::Crosswalk)
        marking.skew = -readFloat(row[6]) / 100.f;
    else if (marking.type == MarkingType::SolidLine)
        marking.isYellow = readSolidLineIsYellow(row[6]);

    return marking;
}
} // namespace blendiny::World
