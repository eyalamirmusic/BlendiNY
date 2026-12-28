#include "Common.h"

#include <blendiny/World/TileDecoder.h>

using namespace nano;
using namespace blendiny::World;

namespace FurnitureTests
{
Tile tileWithFurniture(const std::string& row)
{
    return parseTile({3, -4}, R"({"d":{"f":[)" + row + "]}}");
}

Furniture furnitureFrom(const std::string& row)
{
    return tileWithFurniture(row).furniture[0];
}

template <typename Detail>
Detail detailFrom(const std::string& row)
{
    return std::get<Detail>(furnitureFrom(row).detail);
}

std::string errorFromFurniture(const std::string& row)
{
    return WorldTests::errorFrom([&] { tileWithFurniture(row); });
}

auto tPlain = test("Furniture/decodesKindsWithoutDetail") = []
{
    auto hydrant = furnitureFrom(R"([-715.08,469,"hydrant",-1.25])");
    check(hydrant.kind == FurnitureKind::Hydrant);
    check(hydrant.position == PointXZ {-715.08f, 469.f});
    check(hydrant.yaw == -1.25f);
    check(std::holds_alternative<std::monostate>(hydrant.detail));

    check(furnitureFrom(R"([0,0,"link",0])").kind == FurnitureKind::PhoneKiosk);
    check(furnitureFrom(R"([0,0,"stand",0])").kind == FurnitureKind::Newsstand);
};

auto tStyles = test("Furniture/decodesStyles") = []
{
    check(detailFrom<RackStyle>(R"([0,0,"rack",0,1])") == RackStyle::WideHoop);
    check(detailFrom<BinStyle>(R"([0,0,"bin",0,4])") == BinStyle::SquareCompactor);
    check(detailFrom<BenchStyle>(R"([0,0,"bench",0,1])") == BenchStyle::WithBack);
};

auto tShelter = test("Furniture/decodesABusShelter") = []
{
    auto shelter = detailFrom<BusShelter>(R"([0,0,"shelter",0,"PARK ROW"])");
    check(shelter.street == "PARK ROW");
};

auto tSubway = test("Furniture/decodesSubwayEntrances") = []
{
    auto stairs = furnitureFrom(R"([0,0,"subway",0,["125 St","A C B D",0]])");
    check(stairs.kind == FurnitureKind::SubwayStairs);

    auto& exit = std::get<SubwayEntrance>(stairs.detail);
    check(exit.station == "125 St");
    check(exit.routes == "A C B D");
    check(!exit.isEntry);

    auto elevator = furnitureFrom(R"([0,0,"lift",0,["125 St","A",1]])");
    check(elevator.kind == FurnitureKind::SubwayElevator);
    check(std::get<SubwayEntrance>(elevator.detail).isEntry);
};

auto tFullSignal = test("Furniture/decodesAFullSignal") = []
{
    auto signal = detailFrom<SignalPole>(
        R"([0,0,"signal",0,[[0.5,-1],"E  22 ST","1 AVE",1.5,-3,9,1,"SoHo",6]])");

    check(signal.headYaws == eacp::Vector<float> {0.5f, -1.f});
    check(signal.blades.streets[0] == "E  22 ST");
    check(signal.blades.streets[1] == "1 AVE");
    check(signal.blades.yaws[0] == 1.5f);
    check(signal.blades.yaws[1] == -3.f);
    check(signal.blades.historicDistrict == "SoHo");
    check(signal.oneWayArrows == 9);
    check(signal.isAudible);
    check(signal.plateFlags == 6);
};

auto tShortSignal = test("Furniture/signalFieldsMayBeNullOrCutOff") = []
{
    auto isBare = [](const std::string& row)
    {
        auto signal = detailFrom<SignalPole>(row);
        return signal.headYaws.empty() && signal.blades.historicDistrict.empty()
               && signal.oneWayArrows == 0 && !signal.isAudible
               && signal.plateFlags == 0;
    };

    check(isBare(R"([0,0,"signal",0,[[],"A","B",1,2]])"));
    check(isBare(R"([0,0,"signal",0,[[],"A","B",1,2,null,null,null,null]])"));

    auto onlyPlates = detailFrom<SignalPole>(
        R"([0,0,"signal",0,[[],"A","B",1,2,null,null,null,8]])");
    check(onlyPlates.plateFlags == 8);
};

auto tLamps = test("Furniture/decodesLamps") = []
{
    auto plain = detailFrom<StreetLamp>(R"([0,0,"lamp",0,0])");
    check(!plain.sign);
    check(!plain.blades);

    auto parking = detailFrom<StreetLamp>(
        R"([0,0,"lamp",0,[1,3,"TUESDAY","9AM-10AM"],["A ST","B ST",1,2,"SoHo"]])");
    check(parking.sign->rule == ParkingRule::NoParking);
    check(parking.sign->arrows == 3);
    check(parking.sign->days == "TUESDAY");
    check(parking.sign->hours == "9AM-10AM");
    check(parking.blades->streets[1] == "B ST");
    check(parking.blades->yaws[1] == 2.f);
    check(parking.blades->historicDistrict == "SoHo");

    auto stopping =
        detailFrom<StreetLamp>(R"([0,0,"lamp",0,[3,1],["A ST","B ST",1,2]])");
    check(stopping.sign->rule == ParkingRule::NoStopping);
    check(stopping.sign->days.empty());
    check(stopping.blades->historicDistrict.empty());
};

auto tLengths = test("Furniture/wrongLengthsAreErrors") = []
{
    for (auto row: {R"([0,0,"hydrant"])",
                    R"([0,0,"hydrant",0,1])",
                    R"([0,0,"rack",0])",
                    R"([0,0,"rack",0,1,1])",
                    R"([0,0,"lamp",0])",
                    R"([0,0,"lamp",0,[1,3]])",
                    R"([0,0,"lamp",0,[2,3,"TUESDAY","9AM-10AM"]])",
                    R"([0,0,"lamp",0,0,["A ST","B ST",1]])",
                    R"([0,0,"subway",0,["125 St","A"]])",
                    R"([0,0,"signal",0,[[],"A","B",1]])",
                    R"([0,0,"signal",0,[[1,2,3],"A","B",1,2]])"})
    {
        auto error = errorFromFurniture(row);
        check(error.starts_with("tile 3_-4: furniture 0: "));
        check(error.find(" elements instead of ") != std::string::npos);
    }
};

auto tCodes = test("Furniture/unknownCodesAreErrors") = []
{
    auto isUnknown = [](const std::string& row, const std::string& what)
    { return errorFromFurniture(row) == "tile 3_-4: furniture 0: unknown " + what; };

    check(isUnknown(R"([0,0,"meter",0,0])", "furniture kind 'meter'"));
    check(isUnknown(R"([0,0,"rack",0,2])", "rack style 2"));
    check(isUnknown(R"([0,0,"bin",0,7])", "bin style 7"));
    check(isUnknown(R"([0,0,"bench",0,-1])", "bench style -1"));
    check(isUnknown(R"([0,0,"lamp",0,1])", "lamp sign 1"));
    check(isUnknown(R"([0,0,"lamp",0,[4,0]])", "parking rule 4"));
    check(isUnknown(R"([0,0,"lamp",0,[2,4]])", "parking sign arrows 4"));
    check(isUnknown(R"([0,0,"lift",0,["125 St","A",2]])", "subway entry 2"));
    check(isUnknown(R"([0,0,"signal",0,[[],"A","B",1,2,3]])", "one-way arrows 3"));
    check(isUnknown(R"([0,0,"signal",0,[[],"A","B",1,2,0,2]])", "audible signal 2"));
};
} // namespace FurnitureTests
