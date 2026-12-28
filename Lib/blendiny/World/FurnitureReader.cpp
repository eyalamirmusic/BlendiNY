#include "FurnitureReader.h"

#include "JsonFields.h"

#include <stdexcept>
#include <utility>

namespace blendiny::World
{
namespace
{
constexpr auto furnitureKindNames =
    std::array {std::pair {"hydrant", FurnitureKind::Hydrant},
                std::pair {"rack", FurnitureKind::Rack},
                std::pair {"signal", FurnitureKind::Signal},
                std::pair {"lamp", FurnitureKind::Lamp},
                std::pair {"bin", FurnitureKind::Bin},
                std::pair {"link", FurnitureKind::PhoneKiosk},
                std::pair {"bench", FurnitureKind::Bench},
                std::pair {"shelter", FurnitureKind::BusShelter},
                std::pair {"subway", FurnitureKind::SubwayStairs},
                std::pair {"stand", FurnitureKind::Newsstand},
                std::pair {"lift", FurnitureKind::SubwayElevator}};

FurnitureKind furnitureKindFromName(const std::string& name)
{
    for (auto& [kindName, kind]: furnitureKindNames)
        if (name == kindName)
            return kind;

    throw std::runtime_error("unknown furniture kind '" + name + "'");
}

void requireLengthBetween(const Miro::JSON& array,
                          int shortest,
                          int longest,
                          const std::string& name)
{
    auto actual = array.asArray().size();

    if (actual < shortest || actual > longest)
        throw std::runtime_error(name + " has " + std::to_string(actual)
                                 + " elements instead of " + std::to_string(shortest)
                                 + " to " + std::to_string(longest));
}

int readCodeBetween(const Miro::JSON& value,
                    int lowest,
                    int highest,
                    const std::string& name)
{
    auto code = readInt(value);

    if (code < lowest || code > highest)
        throw std::runtime_error("unknown " + name + " " + std::to_string(code));

    return code;
}

// Null when the row was cut short before the field.
const Miro::JSON& fieldOrNull(const Miro::JSON& row, int index)
{
    static const auto null = Miro::JSON {};
    return index < row.asArray().size() ? row[index] : null;
}

int readOptionalCode(const Miro::JSON& row,
                     int index,
                     int highest,
                     const std::string& name)
{
    auto& field = fieldOrNull(row, index);
    return field.isNull() ? 0 : readCodeBetween(field, 0, highest, name);
}

std::string readOptionalText(const Miro::JSON& row, int index)
{
    auto& field = fieldOrNull(row, index);
    return field.isNull() ? std::string {} : field.asString();
}

NameBlades
    readNameBlades(const Miro::JSON& row, int firstStreet, int historicDistrict)
{
    auto blades = NameBlades {};
    blades.streets = {row[firstStreet].asString(), row[firstStreet + 1].asString()};
    blades.yaws = {readFloat(row[firstStreet + 2]), readFloat(row[firstStreet + 3])};
    blades.historicDistrict = readOptionalText(row, historicDistrict);
    return blades;
}

int readOneWayArrows(const Miro::JSON& row)
{
    auto arrows = readOptionalCode(row, 5, 15, "one-way arrows");

    if ((arrows & 3) == 3 || (arrows >> 2) == 3)
        throw std::runtime_error("unknown one-way arrows " + std::to_string(arrows));

    return arrows;
}

SignalPole readSignalPole(const Miro::JSON& row)
{
    requireLengthBetween(row, 5, 9, "a signal");
    requireLengthBetween(row[0], 0, 2, "a signal's head list");

    auto pole = SignalPole {};

    for (auto& yaw: row[0].asArray())
        pole.headYaws.add(readFloat(yaw));

    pole.blades = readNameBlades(row, 1, 7);
    pole.oneWayArrows = readOneWayArrows(row);
    pole.isAudible = readOptionalCode(row, 6, 1, "audible signal") == 1;
    pole.plateFlags = readOptionalCode(row, 8, 15, "plate flags");
    return pole;
}

ParkingSign readParkingSign(const Miro::JSON& row)
{
    requireLengthBetween(row, 2, 4, "a parking sign");

    auto sign = ParkingSign {};
    sign.rule = (ParkingRule) readCodeBetween(row[0], 1, 3, "parking rule");
    sign.arrows = readCodeBetween(row[1], 0, 3, "parking sign arrows");

    if (sign.rule == ParkingRule::NoParking)
    {
        requireLength(row, 4, "a no parking sign");
        sign.days = row[2].asString();
        sign.hours = row[3].asString();
    }
    else
    {
        requireLength(row, 2, "a no standing or stopping sign");
    }

    return sign;
}

StreetLamp readStreetLamp(const Miro::JSON& row)
{
    auto lamp = StreetLamp {};

    if (row[4].isArray())
        lamp.sign = readParkingSign(row[4]);
    else
        readCodeBetween(row[4], 0, 0, "lamp sign");

    auto& post = fieldOrNull(row, 5);

    if (!post.isNull())
    {
        requireLengthBetween(post, 4, 5, "a lamp's name blades");
        lamp.blades = readNameBlades(post, 0, 4);
    }

    return lamp;
}

SubwayEntrance readSubwayEntrance(const Miro::JSON& row)
{
    requireLength(row, 3, "a subway entrance");

    auto entrance = SubwayEntrance {};
    entrance.station = row[0].asString();
    entrance.routes = row[1].asString();
    entrance.isEntry = readCodeBetween(row[2], 0, 1, "subway entry") == 1;
    return entrance;
}

void requireFurnitureLength(const Miro::JSON& row, FurnitureKind kind)
{
    switch (kind)
    {
        case FurnitureKind::Hydrant:
        case FurnitureKind::PhoneKiosk:
        case FurnitureKind::Newsstand:
            return requireLength(row, 4, "a furniture row");

        case FurnitureKind::Lamp:
            return requireLengthBetween(row, 5, 6, "a lamp row");

        default:
            return requireLength(row, 5, "a furniture row");
    }
}

Furniture::Detail readFurnitureDetail(const Miro::JSON& row, FurnitureKind kind)
{
    switch (kind)
    {
        case FurnitureKind::Rack:
            return (RackStyle) readCodeBetween(row[4], 0, 1, "rack style");

        case FurnitureKind::Bin:
            return (BinStyle) readCodeBetween(row[4], 0, 6, "bin style");

        case FurnitureKind::Bench:
            return (BenchStyle) readCodeBetween(row[4], 0, 1, "bench style");

        case FurnitureKind::Signal:
            return readSignalPole(row[4]);

        case FurnitureKind::Lamp:
            return readStreetLamp(row);

        case FurnitureKind::BusShelter:
            return BusShelter {row[4].asString()};

        case FurnitureKind::SubwayStairs:
        case FurnitureKind::SubwayElevator:
            return readSubwayEntrance(row[4]);

        case FurnitureKind::Hydrant:
        case FurnitureKind::PhoneKiosk:
        case FurnitureKind::Newsstand:
            break;
    }

    return {};
}
} // namespace

Furniture readFurniture(const Miro::JSON& row)
{
    requireLengthBetween(row, 4, 6, "a furniture row");

    auto furniture = Furniture {};
    furniture.position = {readFloat(row[0]), readFloat(row[1])};
    furniture.kind = furnitureKindFromName(row[2].asString());
    furniture.yaw = readFloat(row[3]);

    requireFurnitureLength(row, furniture.kind);
    furniture.detail = readFurnitureDetail(row, furniture.kind);
    return furniture;
}
} // namespace blendiny::World
