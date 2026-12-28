#include "TileDecoder.h"

#include "AmenityReader.h"
#include "Errors.h"
#include "FurnitureReader.h"
#include "Gzip.h"
#include "JsonRows.h"
#include "RoadMarkingReader.h"
#include "SidewalkSectionReader.h"
#include "StreetSegmentReader.h"
#include "Surface.h"
#include "TrafficLaneReader.h"
#include "TreeReader.h"

namespace blendiny::World
{
namespace
{
eacp::Vector<Ring> readHoles(const Miro::JSON& array)
{
    auto holes = eacp::Vector<Ring> {};

    for (auto& hole: array.asArray())
        holes.add(readFlatCentimetreRing(hole));

    return holes;
}

RoofSection readRoofSection(const Miro::JSON& row)
{
    requireLength(row, 4, "a roof survey row");

    auto section = RoofSection {};
    section.top = readCentimetresAsMetres(row[0]);
    section.outline = readFlatCentimetreRing(row[1]);
    section.holes = readHoles(row[2]);
    section.start = readCentimetresAsMetres(row[3]);
    return section;
}

std::optional<eacp::Vector<RoofSection>> readRoofSurvey(const Miro::JSON& value)
{
    if (value.isNull())
        return {};

    auto sections = eacp::Vector<RoofSection> {};

    for (auto& row: value.asArray())
        sections.add(readRoofSection(row));

    return sections;
}

eacp::Vector<int> readEdgeStreets(const Miro::JSON& array, int numEdges)
{
    requireLength(array, numEdges, "the edge list");

    auto streets = eacp::Vector<int> {};
    streets.reserve(numEdges);

    for (auto& street: array.asArray())
        streets.add(readInt(street));

    return streets;
}

Building readBuilding(const Miro::JSON& row)
{
    requireLength(row, 17, "a building row");

    auto building = Building {};
    building.bin = readInt(row[0]);
    building.height = readCentimetresAsMetres(row[1]);
    building.type = readInt(row[2]);
    building.paletteVariant = readInt(row[3]);
    building.yearBuilt = readInt(row[4]);
    building.floors = readInt(row[5]);
    building.groundStoreyHeight = readCentimetresAsMetres(row[6]);
    building.landUse = readInt(row[7]);
    building.buildingClass = row[8].asString();
    building.address = row[9].asString();
    building.outline = readFlatCentimetreRing(row[10]);
    building.edgeStreets = readEdgeStreets(row[11], building.outline.size());
    building.holes = readHoles(row[12]);
    building.style = row[13].asString();
    building.material = row[14].asString();
    building.roofSurvey = readRoofSurvey(row[16]);
    return building;
}

eacp::Vector<std::uint32_t>
    readIndices(const Miro::JSON& array, int indicesPerElement, int numPoints)
{
    auto& values = array.asArray();

    if (values.size() % indicesPerElement != 0)
        throw std::runtime_error("an index list ends inside an element");

    auto indices = eacp::Vector<std::uint32_t> {};
    indices.reserve(values.size());

    for (auto& value: values)
    {
        auto index = readInt(value);

        if (index < 0 || index >= numPoints)
            throw std::runtime_error("point index " + std::to_string(index)
                                     + " is out of range for "
                                     + std::to_string(numPoints) + " points");

        indices.add((std::uint32_t) index);
    }

    return indices;
}

GroundLayer readGroundLayer(const Miro::JSON& row)
{
    requireLength(row, 4, "a ground layer");

    auto layer = GroundLayer {};
    layer.surface = (int) surfaceFromCode(readInt(row[0]));
    layer.points = readFlatCentimetrePoints(row[1]);
    layer.triangleIndices = readIndices(row[2], 3, layer.points.size());
    layer.skirtIndices = readIndices(row[3], 2, layer.points.size());
    return layer;
}
} // namespace

Tile parseTile(TileKey key, std::string_view json)
{
    return withContext(
        "tile " + key.name(),
        [&]
        {
            auto members = splitMembers(json);
            auto tile = Tile {};
            tile.key = key;

            tile.buildings = readRows(
                parseOptionalMember(members, "b"), "building", readBuilding);
            tile.ground = readRows(
                parseOptionalMember(members, "g"), "ground layer", readGroundLayer);

            auto details = splitOptionalMember(members, "d");
            tile.roadMarkings = readRows(
                parseOptionalMember(details, "m"), "road marking", readRoadMarking);
            tile.trees =
                readRows(parseOptionalMember(details, "t"), "tree", readTree);
            tile.streets = readRows(
                parseOptionalMember(members, "r"), "street", readStreetSegment);
            tile.trafficLanes = readRows(
                parseOptionalMember(details, "v"), "traffic lane", readTrafficLane);
            tile.sidewalks = readRows(parseOptionalMember(details, "p"),
                                      "sidewalk section",
                                      readSidewalkSection);
            tile.furniture = readRows(
                parseOptionalMember(details, "f"), "furniture", readFurniture);
            tile.amenities =
                readRows(parseOptionalMember(details, "a"), "amenity", readAmenity);

            return tile;
        });
}

Tile decodeTile(TileKey key, GameData::Bytes gzipMember)
{
    auto json =
        withContext("tile " + key.name(), [&] { return inflateGzip(gzipMember); });

    return parseTile(key, json);
}
} // namespace blendiny::World
