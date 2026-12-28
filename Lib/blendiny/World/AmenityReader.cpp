#include "AmenityReader.h"

#include "JsonFields.h"

#include <array>
#include <stdexcept>
#include <utility>

namespace blendiny::World
{
namespace
{
constexpr auto amenityKindNames =
    std::array {std::pair {"bench", AmenityKind::Bench},
                std::pair {"handball", AmenityKind::HandballCourt},
                std::pair {"play", AmenityKind::Playground},
                std::pair {"basketball", AmenityKind::BasketballCourt},
                std::pair {"base", AmenityKind::BaseballField},
                std::pair {"tennis", AmenityKind::TennisCourt},
                std::pair {"basketballHalf", AmenityKind::HalfBasketballCourt},
                std::pair {"soccer", AmenityKind::SoccerField},
                std::pair {"volleyball", AmenityKind::VolleyballCourt},
                std::pair {"pool", AmenityKind::Pool},
                std::pair {"football", AmenityKind::FootballField},
                std::pair {"hockey", AmenityKind::HockeyRink}};

AmenityKind amenityKindFromName(const std::string& name)
{
    for (auto& [kindName, kind]: amenityKindNames)
        if (name == kindName)
            return kind;

    throw std::runtime_error("unknown amenity kind '" + name + "'");
}

int readAmenityFlags(const Miro::JSON& value)
{
    auto flags = readInt(value);

    if (flags < 0 || flags > 3)
        throw std::runtime_error("unknown amenity flags " + std::to_string(flags));

    return flags;
}
} // namespace

Amenity readAmenity(const Miro::JSON& row)
{
    requireLength(row, 7, "an amenity row");

    auto amenity = Amenity {};
    amenity.position = {readFloat(row[0]), readFloat(row[1])};
    amenity.kind = amenityKindFromName(row[2].asString());
    amenity.yaw = readFloat(row[3]);
    amenity.width = readFloat(row[4]);
    amenity.depth = readFloat(row[5]);
    amenity.flags = readAmenityFlags(row[6]);
    return amenity;
}
} // namespace blendiny::World
