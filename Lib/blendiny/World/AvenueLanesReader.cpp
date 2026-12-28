#include "AvenueLanesReader.h"

#include "Errors.h"
#include "Gzip.h"
#include "JsonFields.h"

#include <cmath>
#include <map>
#include <stdexcept>

namespace blendiny::World
{
namespace
{
constexpr auto fileName = "avenue-lanes.bin";

using LanesById = std::map<int, const TrafficLane*>;

LanesById indexLanes(const eacp::Vector<Tile>& tiles)
{
    auto lanes = LanesById {};

    for (auto& tile: tiles)
        for (auto& lane: tile.trafficLanes)
            lanes[lane.id] = &lane;

    return lanes;
}

double roundedCentimetres(float metres)
{
    return std::floor((double) metres * 100.0 + 0.5);
}

int positionCheck(PointXZ start)
{
    constexpr auto numChecks = 65536;
    auto sum = roundedCentimetres(start.x) * 37.0 + roundedCentimetres(start.z);
    auto remainder = (int) std::fmod(sum, (double) numChecks);

    return remainder < 0 ? remainder + numChecks : remainder;
}

void requireMinimumLength(const Miro::JSON& row, int length)
{
    auto actual = row.asArray().size();

    if (actual < length)
        throw std::runtime_error("the row has " + std::to_string(actual)
                                 + " elements, fewer than "
                                 + std::to_string(length));
}

bool readFlag(const Miro::JSON& value)
{
    auto flag = readInt(value);

    if (flag != 0 && flag != 1)
        throw std::runtime_error(std::to_string(flag) + " is not a flag");

    return flag == 1;
}

// The points from `firstIndex` to the row's end, in centimetres from `origin`.
eacp::Vector<PointXZ>
    readCentimetrePath(const Miro::JSON& row, int firstIndex, PointXZ origin)
{
    auto numCoordinates = row.asArray().size() - firstIndex;

    if (numCoordinates < 4 || numCoordinates % 2 != 0)
        throw std::runtime_error("a lane path has " + std::to_string(numCoordinates)
                                 + " coordinates");

    auto path = eacp::Vector<PointXZ> {};
    path.reserve(numCoordinates / 2);

    for (auto index = firstIndex; index < row.asArray().size(); index += 2)
        path.add({origin.x + readCentimetresAsMetres(row[index]),
                  origin.z + readCentimetresAsMetres(row[index + 1])});

    return path;
}

int readSlot(const Miro::JSON& value)
{
    auto slot = readInt(value);

    if (slot < 1 || slot > ExtraLane::busSlot)
        throw std::runtime_error("unknown lane slot " + std::to_string(slot));

    return slot;
}

TurnSide readTurnSide(const Miro::JSON& value)
{
    auto side = readInt(value);

    if (side != -1 && side != 1)
        throw std::runtime_error("unknown turn side " + std::to_string(side));

    return side < 0 ? TurnSide::Left : TurnSide::Right;
}

ExtraLane readExtraLane(const Miro::JSON& row, const TrafficLane& lane)
{
    requireMinimumLength(row, 5);

    auto extra = ExtraLane {};
    extra.mainLane = lane.id;
    extra.slot = readSlot(row[2]);
    extra.next = readOptionalId(row[3]);
    extra.continuedLane = readOptionalId(row[4]);
    extra.path = readCentimetrePath(row, 5, lane.path[0]);
    return extra;
}

LaneCorner readCorner(const Miro::JSON& row, const TrafficLane& lane)
{
    requireMinimumLength(row, 5);

    auto corner = LaneCorner {};
    corner.lane = lane.id;
    corner.next = readInt(row[2]);
    corner.entryDistance = readCentimetresAsMetres(row[3]);
    corner.side = readTurnSide(row[4]);
    corner.path = readCentimetrePath(row, 5, lane.path.back());
    return corner;
}

LaneRule readRule(const Miro::JSON& row, const TrafficLane& lane)
{
    constexpr auto straightenIndex = 7;
    requireMinimumLength(row, straightenIndex);

    auto rule = LaneRule {};
    rule.lane = lane.id;
    rule.isClosed = readFlag(row[2]);

    if (auto node = readOptionalId(row[3]))
        rule.end = {*node, readDecimetresAsMetres(row[4])};

    rule.next = readOptionalId(row[5]);
    rule.removedStalls = (std::uint32_t) readInt(row[6]);

    if (row.asArray().size() > straightenIndex)
        rule.isStraightened = readFlag(row[straightenIndex]);

    return rule;
}

class RowReader
{
public:
    RowReader(std::string_view json, const eacp::Vector<Tile>& tiles)
        : members(splitMembers(json))
        , lanes(indexLanes(tiles))
    {
    }

    template <typename Element>
    eacp::Vector<Element> read(const std::string& name,
                               Element (*readRow)(const Miro::JSON&,
                                                  const TrafficLane&))
    {
        auto elements = eacp::Vector<Element> {};
        auto parsed = parseMember(members, name);
        auto& rows = parsed.asArray();
        elements.reserve(rows.size());

        for (auto index = 0; index < rows.size(); ++index)
        {
            withContext(name + " " + std::to_string(index),
                        [&]
                        {
                            if (auto* lane = findLane(rows[index]))
                                elements.add(readRow(rows[index], *lane));
                            else
                                ++numDropped;
                        });
        }

        return elements;
    }

    std::set<int> readIds(const std::string& name) const
    {
        auto ids = std::set<int> {};
        auto parsed = parseMember(members, name);

        for (auto& id: parsed.asArray())
            ids.insert(readInt(id));

        return ids;
    }

    int getNumDropped() const { return numDropped; }

private:
    // Null unless the lane still starts where the row was made for.
    const TrafficLane* findLane(const Miro::JSON& row) const
    {
        requireMinimumLength(row, 2);

        auto check = readInt(row[1]);
        auto lane = lanes.find(readInt(row[0]));

        if (lane == lanes.end() || positionCheck(lane->second->path[0]) != check)
            return nullptr;

        return lane->second;
    }

    JsonMembers members;
    LanesById lanes;
    int numDropped = 0;
};

AvenueLanes parseLanes(std::string_view json, const eacp::Vector<Tile>& tiles)
{
    auto reader = RowReader {json, tiles};

    auto lanes = AvenueLanes {};
    lanes.extraLanes = reader.read("links", readExtraLane);
    lanes.corners = reader.read("corners", readCorner);
    lanes.rules = reader.read("rules", readRule);
    lanes.parkways = reader.readIds("parkways");
    lanes.numDroppedRows = reader.getNumDropped();
    return lanes;
}

// One street on Roosevelt Island, from its first lane to its last.
constexpr auto lanesThroughQueensboroPiers = {13887, 3320, 9936, 2471, 1749};
} // namespace

AvenueLanes embeddedAvenueLanes(const eacp::Vector<Tile>& tiles)
{
    auto lanes = decodeAvenueLanes(GameData::get("data/avenue-lanes.bin"), tiles);

    for (auto lane: lanesThroughQueensboroPiers)
        lanes.rules.add({.lane = lane, .isClosed = true});

    return lanes;
}

AvenueLanes decodeAvenueLanes(GameData::Bytes gzipMember,
                              const eacp::Vector<Tile>& tiles)
{
    return withContext(fileName,
                       [&] { return parseLanes(inflateGzip(gzipMember), tiles); });
}

AvenueLanes parseAvenueLanes(std::string_view json, const eacp::Vector<Tile>& tiles)
{
    return withContext(fileName, [&] { return parseLanes(json, tiles); });
}
} // namespace blendiny::World
