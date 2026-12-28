#include "FarLand.h"

#include "Errors.h"
#include "JsonFields.h"
#include "LittleEndian.h"

#include <eacp/Core/Maths/Maths.h>
#include <eacp/Core/Utils/Base64.h>

#include <set>
#include <utility>

namespace blendiny::World
{
namespace
{
constexpr auto valuesPerPoint = 4;
constexpr auto valuesPerBuilding = 9;
constexpr auto valuesPerTreeGroup = 5;

using Integers = eacp::Vector<int>;

Integers readIntegerRows(const JsonMembers& members,
                         const std::string& name,
                         int valuesPerRow)
{
    auto array = parseMember(members, name);
    auto& elements = array.asArray();

    if (elements.size() % valuesPerRow != 0)
        throw std::runtime_error("'" + name + "' ends inside a row");

    auto values = Integers {};
    values.reserve(elements.size());

    for (auto& element: elements)
        values.add(readInt(element));

    return values;
}

int requireCode(int code, int numCodes, const std::string& name)
{
    if (code < 0 || code >= numCodes)
        throw std::runtime_error("unknown " + name + " " + std::to_string(code));

    return code;
}

FarPoint pointAt(const Integers& values, int first)
{
    constexpr auto numKinds = 3;
    auto kind = requireCode(values[first + 3], numKinds, "land label");

    return {{(float) values[first], (float) values[first + 2]},
            (float) values[first + 1],
            (FarPointKind) kind};
}

FarBuilding buildingAt(const Integers& values, int first)
{
    constexpr auto numForms = 6;

    auto building = FarBuilding {};
    building.position = {(float) values[first], (float) values[first + 1]};
    building.ground = (float) values[first + 2];
    building.height = (float) values[first + 3];
    building.width = (float) values[first + 4];
    building.depth = (float) values[first + 5];
    building.rotation = eacp::Maths::radians((float) values[first + 6]);
    building.paint = requireCode(values[first + 7], numFarPaints, "paint");
    building.form = (FarForm) requireCode(values[first + 8], numForms, "form");

    return building;
}

// Two in Brooklyn whose survey lacks everything below the roof plant.
bool replacementIsOnlyRoofPlant(PointXZ position)
{
    return position == PointXZ {1651.f, 1718.f}
           || position == PointXZ {1838.f, 1419.f};
}

std::uint32_t signatureOf(const Integers& buildings, const Integers& trees)
{
    constexpr auto start = 0x811c9dc5u;
    constexpr auto prime = 16777619u;
    auto signature = start;

    for (auto* values: {&buildings, &trees})
        for (auto value: *values)
            signature = (signature ^ (std::uint32_t) value) * prime;

    return signature;
}

class WaterfrontReader
{
public:
    explicit WaterfrontReader(GameData::Bytes bytesToUse)
        : bytes(bytesToUse)
    {
    }

    int readByte() { return bytes[advance(1)]; }
    int readShort() { return readLittleEndian16(bytes, advance(2)); }
    std::uint32_t readWord() { return readLittleEndian32(bytes, advance(4)); }

    float readQuarterMetres()
    {
        constexpr auto unitsPerMetre = 4.f;
        return (float) (std::int16_t) readShort() / unitsPerMetre;
    }

    // One bit per row, lowest first.
    GameData::Bytes readMask(int numRows)
    {
        auto size = readShort();

        if (size != (numRows + 7) / 8)
            throw std::runtime_error("a mask has the wrong length");

        return {bytes.data() + advance(size), (std::size_t) size};
    }

    void skip(int count) { advance(count); }

    void requireEnd() const
    {
        if (position != bytes.size())
            throw std::runtime_error("there are bytes after the last block");
    }

private:
    int advance(int count)
    {
        if (count > bytes.size() - position)
            throw std::runtime_error("the data ends too soon");

        auto start = position;
        position += count;
        return start;
    }

    GameData::Bytes bytes;
    int position = 0;
};

bool isMasked(GameData::Bytes mask, int row)
{
    return (mask[row / 8] >> (row % 8) & 1) != 0;
}

WaterfrontBlock readBlock(WaterfrontReader& reader)
{
    constexpr auto materialBits = 15;
    constexpr auto bytesPerRoofTriangle = 3;

    auto block = WaterfrontBlock {};
    block.material = requireCode(
        reader.readByte() & materialBits, numWaterfrontMaterials, "material");
    block.seed = (std::uint8_t) reader.readByte();
    block.bottom = reader.readQuarterMetres();
    block.top = reader.readQuarterMetres();

    auto numPoints = reader.readByte();
    auto numRoofTriangles = reader.readByte();

    if (numPoints < 3)
        throw std::runtime_error("an outline has fewer than 3 points");

    block.outline.reserve(numPoints);

    for (auto index = 0; index < numPoints; ++index)
    {
        auto x = reader.readQuarterMetres();
        auto z = reader.readQuarterMetres();
        block.outline.add({x, z});
    }

    reader.skip(numRoofTriangles * bytesPerRoofTriangle);
    return block;
}

struct Waterfront
{
    eacp::Vector<WaterfrontBlock> blocks;

    std::set<int> replacedRows;
};

Waterfront readWaterfront(const std::string& base64,
                          const Integers& buildings,
                          const Integers& trees)
{
    constexpr auto magic = 0x31574648u;
    auto decoded = eacp::Base64::decode(base64);

    if (!decoded)
        throw std::runtime_error("it is not valid base64");

    auto reader =
        WaterfrontReader {{(const std::uint8_t*) decoded->data(), decoded->size()}};

    if (reader.readWord() != magic)
        throw std::runtime_error("it does not start with HFW1");

    if (reader.readWord() != signatureOf(buildings, trees))
        throw std::runtime_error("it was made for other buildings and trees");

    auto waterfront = Waterfront {};
    auto numChunks = reader.readShort();
    auto numBuildings = buildings.size() / valuesPerBuilding;
    auto mask = reader.readMask(numBuildings);
    reader.readMask(trees.size() / valuesPerTreeGroup);

    for (auto row = 0; row < numBuildings; ++row)
        if (isMasked(mask, row))
            waterfront.replacedRows.insert(row);

    for (auto chunk = 0; chunk < numChunks; ++chunk)
    {
        constexpr auto bytesOfVertexAndIndexCounts = 6;
        reader.skip(bytesOfVertexAndIndexCounts);
        auto numBlocks = reader.readShort();

        for (auto block = 0; block < numBlocks; ++block)
            waterfront.blocks.add(readBlock(reader));
    }

    reader.requireEnd();
    return waterfront;
}

void readLand(FarLand& far, const JsonMembers& members)
{
    auto land = readIntegerRows(members, "land", valuesPerPoint);
    auto indices = readIntegerRows(members, "indices", 3);

    far.points.reserve(land.size() / valuesPerPoint);
    far.triangleIndices.reserve(indices.size());

    for (auto first = 0; first < land.size(); first += valuesPerPoint)
        far.points.add(pointAt(land, first));

    for (auto index: indices)
    {
        if (index < 0 || index >= far.points.size())
            throw std::runtime_error("there is no land point "
                                     + std::to_string(index));

        far.triangleIndices.add((std::uint32_t) index);
    }
}

void readBuildings(FarLand& far, const JsonMembers& members)
{
    auto buildings = readIntegerRows(members, "buildings", valuesPerBuilding);
    auto trees = readIntegerRows(members, "trees", valuesPerTreeGroup);
    auto encoded = parseOptionalMember(members, "waterfront");
    auto waterfront = Waterfront {};

    if (!encoded.isNull())
        waterfront = withContext(
            "waterfront",
            [&] { return readWaterfront(encoded.asString(), buildings, trees); });

    for (auto first = 0; first < buildings.size(); first += valuesPerBuilding)
    {
        auto isReplaced =
            waterfront.replacedRows.contains(first / valuesPerBuilding);
        auto building = buildingAt(buildings, first);

        if (!isReplaced || replacementIsOnlyRoofPlant(building.position))
            far.buildings.add(building);
    }

    far.waterfront = std::move(waterfront.blocks);
    far.numTreeGroups = trees.size() / valuesPerTreeGroup;
}
} // namespace

FarLand FarLand::parse(std::string_view json)
{
    return withContext("horizon.json",
                       [&]
                       {
                           auto members = splitMembers(json);
                           auto far = FarLand {};
                           readLand(far, members);
                           readBuildings(far, members);
                           return far;
                       });
}

FarLand FarLand::embedded()
{
    return parse(asText(GameData::get("data/horizon.json")));
}
} // namespace blendiny::World
