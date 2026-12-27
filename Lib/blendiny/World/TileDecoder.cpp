#include "TileDecoder.h"

#include "Errors.h"
#include "Gzip.h"
#include "JsonFields.h"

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
    constexpr auto highestSurface = 11;
    requireLength(row, 4, "a ground layer");

    auto layer = GroundLayer {};
    layer.surface = readInt(row[0]);

    if (layer.surface < 0 || layer.surface > highestSurface)
        throw std::runtime_error("unknown surface code "
                                 + std::to_string(layer.surface));

    layer.points = readFlatCentimetrePoints(row[1]);
    layer.triangleIndices = readIndices(row[2], 3, layer.points.size());
    layer.skirtIndices = readIndices(row[3], 2, layer.points.size());
    return layer;
}

template <typename Element>
eacp::Vector<Element> readRows(const Miro::JSON& array,
                               const std::string& rowName,
                               Element (*readRow)(const Miro::JSON&))
{
    auto& rows = array.asArray();
    auto elements = eacp::Vector<Element> {};
    elements.reserve(rows.size());

    for (auto index = 0; index < rows.size(); ++index)
        elements.add(withContext(rowName + " " + std::to_string(index),
                                 [&] { return readRow(rows[index]); }));

    return elements;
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

            if (members.contains("b"))
                tile.buildings =
                    readRows(parseMember(members, "b"), "building", readBuilding);

            if (auto ground = parseMember(members, "g"); !ground.isNull())
                tile.ground = readRows(ground, "ground layer", readGroundLayer);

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
