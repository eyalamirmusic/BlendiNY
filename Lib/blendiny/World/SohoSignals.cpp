// Ported from Manhattan's districts/sohoStreet.js, Copyright (c) 2026 Blendi, under
// the MIT License. See THIRD_PARTY.md.

#include "SohoSignals.h"

#include "Angles.h"

#include <array>
#include <cmath>

namespace blendiny::World
{
namespace
{
struct SignalledStreet
{
    const char* name = nullptr;
    float z = 0.f;
    float halfRoad = 0.f;
    bool isEastbound = false;
};

constexpr auto signalledStreets =
    std::array {SignalledStreet {"PRINCE ST", -315.f, 5.7f, false},
                SignalledStreet {"SPRING ST", -154.f, 5.7f, true},
                SignalledStreet {"BROOME ST", 10.f, 6.7f, false},
                SignalledStreet {"GRAND ST", 135.f, 5.7f, true}};

struct SignalledAvenue
{
    const char* name = nullptr;
    float x = 0.f;
    bool isTwoWay = false;
};

constexpr auto signalledWestBroadway = SignalledAvenue {"W  BROADWAY", -150.f, true};
constexpr auto signalledBroadway = SignalledAvenue {"BROADWAY", 160.f, false};

// At one of a crossing's four corners: `side` is 1 east of the avenue and `end` is 1
// south of the street, or -1.
Furniture poleAt(const SignalledAvenue& avenue,
                 const SignalledStreet& street,
                 int side,
                 int end)
{
    constexpr auto metresFromAvenue = 9.448f;
    constexpr auto metresFromStreet = 0.549f;

    auto eastbound = street.isEastbound ? 1 : -1;
    auto facesStreet = side == eastbound;

    auto signal = SignalPole {};
    signal.blades = {.streets = {street.name, avenue.name},
                     .yaws = {(float) side * quarterTurn, end > 0 ? 0.f : halfTurn},
                     .historicDistrict = "SoHo-Cast Iron"};

    if (avenue.isTwoWay || end > 0)
        signal.headYaws.add(end > 0 ? halfTurn : 0.f);

    if (facesStreet)
        signal.headYaws.add((float) -eastbound * quarterTurn);

    signal.oneWayArrows = facesStreet ? 1 : 2;

    if (!avenue.isTwoWay)
        signal.oneWayArrows += end > 0 ? 4 : 8;

    auto pole = Furniture {};
    pole.kind = FurnitureKind::Signal;
    pole.position = {avenue.x + (float) side * metresFromAvenue,
                     street.z + (float) end * (street.halfRoad + metresFromStreet)};
    pole.yaw = std::atan2((float) -side, (float) -end);
    pole.detail = std::move(signal);
    return pole;
}

eacp::Vector<Furniture> sohoPoles()
{
    auto poles = eacp::Vector<Furniture> {};

    for (auto& street: signalledStreets)
    {
        // The original has no poles at Broadway and Prince Street.
        auto hasBroadwayPoles = &street != &signalledStreets.front();

        for (auto side: {-1, 1})
        {
            for (auto end: {-1, 1})
            {
                poles.add(poleAt(signalledWestBroadway, street, side, end));

                if (hasBroadwayPoles)
                    poles.add(poleAt(signalledBroadway, street, side, end));
            }
        }
    }

    return poles;
}

// The tiles' own pole, where Grand Street's kerb was before SoHo's was drawn.
bool isReplacedPole(const Furniture& furniture)
{
    constexpr auto position = PointXZ {168.31f, 147.39f};

    return furniture.kind == FurnitureKind::Signal
           && std::hypot(furniture.position.x - position.x,
                         furniture.position.z - position.z)
                  < 0.01f;
}
} // namespace

void addSohoSignals(eacp::Vector<Tile>& tiles)
{
    constexpr auto size = (float) TileKey::sizeInMetres;

    for (auto& tile: tiles)
        tile.furniture.eraseIf(isReplacedPole);

    for (auto& pole: sohoPoles())
    {
        auto key = TileKey {(int) std::floor(pole.position.x / size),
                            (int) std::floor(pole.position.z / size)};

        for (auto& tile: tiles)
            if (tile.key == key)
                tile.furniture.add(pole);
    }
}
} // namespace blendiny::World
