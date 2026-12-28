#include "CurbFleet.h"

#include "Angles.h"
#include "Errors.h"
#include "Gzip.h"
#include "LittleEndian.h"

#include <array>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <string>

namespace blendiny::World
{
namespace
{
constexpr auto surveyMagic = std::uint32_t {0x31465243};
constexpr auto magicSize = 4;
constexpr auto groupHeaderSize = 5;
constexpr auto bytesPerCar = 8;
constexpr auto firstSohoCode = 16384;
constexpr auto numLaneCodes = 17408;

constexpr auto paints = std::array<std::uint32_t, 40> {
    0x12161d, 0x32383d, 0x565e66, 0x252b35, 0x909599, 0xc1c4c5, 0xe6e6e4, 0xf6f4ed,
    0x101317, 0x181b21, 0x3e4c58, 0x25374d, 0x102b46, 0x355974, 0x546d83, 0x708a96,
    0x112f2d, 0x324b3e, 0x51635a, 0x93988c, 0x413630, 0x756256, 0xa6a193, 0xc2b39f,
    0x561521, 0x6e2023, 0x94362a, 0xaf231c, 0x93492c, 0xb97938, 0x6d625a, 0x9c9b9a,
    0xe4e6e4, 0xeeeae3, 0xd8d8d0, 0xbbbdbb, 0x233c58, 0x413228, 0xffb000, 0x202d3b};

std::int16_t readSigned16(GameData::Bytes bytes, int offset)
{
    return (std::int16_t) readLittleEndian16(bytes, offset);
}

float readCentimetres(GameData::Bytes bytes, int offset)
{
    return (float) readSigned16(bytes, offset) / 100.f;
}

float readBearing(GameData::Bytes bytes, int offset)
{
    constexpr auto unitsPerHalfTurn = 32768.f;
    return (float) readSigned16(bytes, offset) * std::numbers::pi_v<float>
           / unitsPerHalfTurn;
}

int laneFromCode(int code)
{
    if (code < firstSohoCode)
        return code;

    return code - firstSohoCode + CurbFleet::firstSohoLane;
}

ParkedCar readCar(GameData::Bytes bytes, int offset)
{
    auto shell = (int) bytes[offset + 6];
    auto paint = (std::size_t) bytes[offset + 7];

    if (shell >= CurbFleet::numShells)
        throw std::runtime_error("unknown shell " + std::to_string(shell));

    if (paint >= paints.size())
        throw std::runtime_error("unknown colour " + std::to_string(paint));

    return {.position = {readCentimetres(bytes, offset),
                         readCentimetres(bytes, offset + 2)},
            .yaw = yawFromBearing(readBearing(bytes, offset + 4)),
            .shell = shell,
            .colour = paints[paint]};
}

std::map<int, CurbGroup> readGroups(GameData::Bytes survey)
{
    if (survey.size() < magicSize || readLittleEndian32(survey, 0) != surveyMagic)
        throw std::runtime_error("does not start with CRF1");

    auto groups = std::map<int, CurbGroup> {};
    auto offset = magicSize;

    while (offset < survey.size())
    {
        if (survey.size() - offset < groupHeaderSize)
            throw std::runtime_error("ends inside a group's header");

        auto code = (int) readLittleEndian16(survey, offset);
        auto lane = laneFromCode(code);
        auto checksum = readLittleEndian16(survey, offset + 2);
        auto numCars = (int) survey[offset + 4];
        offset += groupHeaderSize;

        if (code == 0 || code >= numLaneCodes || numCars == 0
            || groups.contains(lane))
            throw std::runtime_error("invalid group for lane "
                                     + std::to_string(lane));

        if (survey.size() - offset < numCars * bytesPerCar)
            throw std::runtime_error("ends inside the cars of lane "
                                     + std::to_string(lane));

        auto& group = groups[lane];
        group.checksum = checksum;
        group.cars.reserve(numCars);

        for (auto index = 0; index < numCars; ++index)
            group.cars.add(readCar(survey, offset + index * bytesPerCar));

        offset += numCars * bytesPerCar;
    }

    return groups;
}

int roundHalfUpToCentimetres(float metres)
{
    return (int) std::floor((double) metres * 100.0 + 0.5);
}
} // namespace

std::uint16_t laneChecksum(PointXZ laneStart)
{
    return (std::uint16_t) (roundHalfUpToCentimetres(laneStart.x) * 37
                            + roundHalfUpToCentimetres(laneStart.z));
}

CurbFleet CurbFleet::parse(GameData::Bytes survey)
{
    return withContext("curb-fleet.bin",
                       [&] { return CurbFleet {readGroups(survey)}; });
}

CurbFleet CurbFleet::embedded()
{
    auto survey = withContext(
        "curb-fleet.bin",
        [] { return inflateGzip(GameData::get("data/curb-fleet.bin")); });

    return parse(
        {reinterpret_cast<const std::uint8_t*>(survey.data()), (int) survey.size()});
}

eacp::Vector<ParkedCar> CurbFleet::carsBeside(const TrafficLane& lane) const
{
    auto found = groups.find(lane.id);

    if (found == groups.end() || lane.path.empty())
        return {};

    auto start = lane.path[0];
    auto& group = found->second;

    if (group.checksum != laneChecksum(start))
        return {};

    auto cars = group.cars;

    for (auto& car: cars)
        car.position = {start.x + car.position.x, start.z + car.position.z};

    return cars;
}
} // namespace blendiny::World
