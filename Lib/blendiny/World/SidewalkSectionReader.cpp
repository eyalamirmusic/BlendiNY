#include "SidewalkSectionReader.h"

#include "JsonFields.h"

#include <cmath>
#include <stdexcept>

namespace blendiny::World
{
namespace
{
constexpr auto firstVertexIndex = 5;

void requireWholeVertices(const Miro::JSON& row)
{
    constexpr auto shortestRow = firstVertexIndex + 4;
    auto length = row.asArray().size();

    if (length < shortestRow || (length - firstVertexIndex) % 2 != 0)
        throw std::runtime_error("a sidewalk row has " + std::to_string(length)
                                 + " elements");
}

eacp::Vector<PointXZ> readPath(const Miro::JSON& row)
{
    auto origin = PointXZ {readFloat(row[0]), readFloat(row[1])};
    auto length = row.asArray().size();

    auto path = eacp::Vector<PointXZ> {};
    path.reserve((length - firstVertexIndex) / 2);

    for (auto index = firstVertexIndex; index < length; index += 2)
        path.add(readDecimetreOffset(row, index, origin));

    return path;
}
} // namespace

SidewalkSection readSidewalkSection(const Miro::JSON& row)
{
    requireWholeVertices(row);

    auto signedLength = readDecimetresAsMetres(row[4]);

    if (signedLength == 0.f)
        throw std::runtime_error("a sidewalk route has no length");

    auto section = SidewalkSection {};
    section.route = readInt(row[2]);
    section.start = readDecimetresAsMetres(row[3]);
    section.routeLength = std::abs(signedLength);
    section.isLoop = signedLength > 0.f;
    section.path = readPath(row);
    return section;
}
} // namespace blendiny::World
