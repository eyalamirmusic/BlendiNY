#pragma once

#include "Points.h"

#include <array>
#include <optional>
#include <string>
#include <variant>

namespace blendiny::World
{
enum class FurnitureKind
{
    Hydrant,
    Rack,
    Signal,
    Lamp,
    Bin,
    PhoneKiosk,
    Bench,
    BusShelter,
    SubwayStairs,
    Newsstand,
    SubwayElevator
};

// The values of the styles and of ParkingRule are Blendi's codes.
enum class RackStyle
{
    PostWithRing = 0,
    WideHoop = 1
};

enum class BinStyle
{
    WireBasket = 0,
    LinedBasket = 1,
    BlueRecycling = 2,
    GreenPaperRecycling = 3,
    SquareCompactor = 4,
    DarkRibbed = 5,
    GreenRibbed = 6
};

enum class BenchStyle
{
    Backless = 0,
    WithBack = 1
};

enum class ParkingRule
{
    NoParking = 1,
    NoStanding = 2,
    NoStopping = 3
};

// The two street name signs on a pole. Each extends from the pole along the local
// z axis of its own yaw.
struct NameBlades
{
    std::array<std::string, 2> streets;
    std::array<float, 2> yaws {};

    // Empty outside the historic districts.
    std::string historicDistrict;
};

struct ParkingSign
{
    ParkingRule rule = ParkingRule::NoParking;

    // 0 for none, 1 or 2 for one side, 3 for both.
    int arrows = 0;

    // Only NoParking has these, such as "MONDAY-FRIDAY" and "7AM-7PM".
    std::string days;
    std::string hours;
};

struct SignalPole
{
    // One per vehicle signal: none, one or two.
    eacp::Vector<float> headYaws;
    NameBlades blades;

    // Two bits per blade, the first blade's lowest: 0 for none, or 1 or 2 for the
    // direction.
    int oneWayArrows = 0;

    // Bits 0 and 1 leave out the first or second blade, bits 2 and 3 flip it.
    int plateFlags = 0;

    bool isAudible = false;
};

struct StreetLamp
{
    std::optional<ParkingSign> sign;
    std::optional<NameBlades> blades;
};

struct BusShelter
{
    std::string street;
};

struct SubwayEntrance
{
    std::string station;

    // Separated by spaces, such as "A C B D".
    std::string routes;
    bool isEntry = true;
};

// Every yaw is in world space, including those in the detail: see Angles.h.
struct Furniture
{
    using Detail = std::variant<std::monostate,
                                RackStyle,
                                BinStyle,
                                BenchStyle,
                                SignalPole,
                                StreetLamp,
                                BusShelter,
                                SubwayEntrance>;

    FurnitureKind kind = FurnitureKind::Hydrant;
    PointXZ position;
    float yaw = 0.f;

    // Holds the type named after the kind. Hydrants, phone kiosks and newsstands
    // have none, and both subway kinds have a SubwayEntrance.
    Detail detail {};
};
} // namespace blendiny::World
