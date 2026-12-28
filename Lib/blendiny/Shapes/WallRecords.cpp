#include "WallRecords.h"

#include "GroundedStoreys.h"
#include "Rings.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Shapes
{
namespace
{
int roundedToInt(double value)
{
    return (int) std::lround(value);
}

// One edge of a ring, walked so that (-dz, dx) points out of the building.
struct Facade
{
    Facade(World::PointXZ fromToUse, World::PointXZ toToUse)
        : from(fromToUse)
        , width(std::hypot(toToUse.x - from.x, toToUse.z - from.z))
        , middle((from.x + toToUse.x) * 0.5f, (from.z + toToUse.z) * 0.5f)
        , normal((from.z - toToUse.z) / width, (toToUse.x - from.x) / width)
    {
    }

    World::PointXZ kerb() const
    {
        return {middle.x + normal.x * kerbDistance,
                middle.z + normal.z * kerbDistance};
    }

    bool runsAlong(const Facade& street, float furthestApart) const
    {
        constexpr auto sameDirection = 0.987f;

        if (normal.x * street.normal.x + normal.z * street.normal.z < sameDirection)
            return false;

        auto x = middle.x - street.from.x;
        auto z = middle.z - street.from.z;
        auto along = x * street.normal.z - z * street.normal.x;
        auto overhang = width * 0.25f;

        return along >= -overhang && along <= street.width + overhang
               && std::abs(x * normal.x + z * normal.z) < furthestApart;
    }

    World::PointXZ from;
    float width = 0.f;
    World::PointXZ middle;
    World::PointXZ normal;
};

bool runsAlongAny(const Facade& facade,
                  const eacp::Vector<Facade>& streets,
                  float furthestApart)
{
    return std::ranges::any_of(streets,
                               [&](auto& street)
                               { return facade.runsAlong(street, furthestApart); });
}

Facade edgeOf(const World::Ring& ring, int index)
{
    return {ring[index], ring[(index + 1) % ring.size()]};
}

Facade facadeOf(const World::SohoFront& front)
{
    auto toEndX = std::cos(front.rotation) * front.width * 0.5f;
    auto toEndZ = -std::sin(front.rotation) * front.width * 0.5f;
    auto [x, z] = front.position;

    return {{x - toEndX, z - toEndZ}, {x + toEndX, z + toEndZ}};
}

eacp::Vector<Facade> streetEdgesOf(const WallSource& source)
{
    constexpr auto shortestStreetEdge = 1.6f;

    auto edges = eacp::Vector<Facade> {};
    auto& outline = source.building.outline;

    for (auto index = 0; index < outline.size(); ++index)
    {
        if (source.edgeFrontages[index] != Frontage::street)
            continue;

        auto edge = edgeOf(outline, index);

        if (edge.width >= shortestStreetEdge)
            edges.add(edge);
    }

    return edges;
}

// What one prism is of its building. Heights are in metres above the building's
// base.
struct Section
{
    float height() const { return top - start; }

    float base = 0.f;
    float start = 0.f;
    float top = 0.f;
    int storeys = 1;
    int startFloor = 0;
    bool standsOnGround = false;
};

struct SectionReader
{
    explicit SectionReader(const WallSource& source)
        : building(source.building)
        , clearance(groundClearanceOf(building.bin))
        , lowestTop(building.height)
        , highestTop(building.height)
    {
        if (hasSurvey())
        {
            auto [lowest, highest] = std::ranges::minmax(
                *building.roofSurvey, {}, &World::RoofSection::top);
            lowestTop = lowest.top;
            highestTop = highest.top;
        }
        else if (!source.prisms.empty())
        {
            unsurveyedBase = source.prisms.front().bottom - clearance;
            hasSetbacks = source.prisms.back().isInferredSetback;

            if (hasSetbacks)
                lowestTop = source.prisms.front().top - unsurveyedBase;
        }
    }

    bool hasSurvey() const
    {
        return building.roofSurvey && !building.roofSurvey->empty();
    }

    double storeysAboveGroundStorey(float height) const
    {
        auto ground = (double) building.groundStoreyHeight;
        return (height - ground) * (building.floors - 1)
               / std::max(1.0, highestTop - ground);
    }

    int storeysBelow(float height) const
    {
        return std::max(1, roundedToInt(storeysAboveGroundStorey(height) + 1.0));
    }

    Section mainSection(const Prism& prism) const
    {
        auto section = Section {};
        section.start = clearance;
        section.top = lowestTop;
        section.base = prism.bottom - section.start;
        section.storeys = hasSurvey() || hasSetbacks ? storeysBelow(lowestTop)
                                                     : std::max(1, building.floors);
        section.standsOnGround = prism.standsOnGround;

        return section;
    }

    Section upperSection(const Prism& prism, float start, float top) const
    {
        auto section = Section {};
        section.start = std::max(start, clearance);
        section.top = top;
        section.base = prism.bottom - section.start;
        section.storeys = std::max(1, storeysBelow(top) - storeysBelow(start));
        section.startFloor =
            std::max(0, roundedToInt(storeysAboveGroundStorey(section.start)));

        return section;
    }

    Section sectionOf(const Prism& prism) const
    {
        if (prism.isInferredSetback)
            return upperSection(
                prism, prism.bottom - unsurveyedBase, prism.top - unsurveyedBase);

        if (!prism.surveySection)
            return mainSection(prism);

        auto& surveyed = (*building.roofSurvey)[*prism.surveySection];
        return upperSection(prism, surveyed.start, surveyed.top);
    }

    const World::Building& building;
    float clearance = 0.f;

    // Metres above sea level. Only for a building without a survey.
    float unsurveyedBase = 0.f;
    bool hasSetbacks = false;

    float lowestTop = 0.f;
    float highestTop = 0.f;
};

int raisedFloors(const Section& section)
{
    constexpr auto lowestStorey = 2.4f;
    constexpr auto highestStorey = 4.8f;

    auto fewest = std::max(1, roundedToInt(section.height() / highestStorey));
    auto most = std::max(fewest, (int) (section.height() / lowestStorey));

    return std::clamp(section.storeys, fewest, most) + 1;
}

struct WallRecorder
{
    WallRecorder(const WallSource& sourceToUse,
                 const BuildingMesh& meshToUse,
                 const World::Terrain& terrainToUse)
        : source(sourceToUse)
        , mesh(meshToUse)
        , terrain(terrainToUse)
        , streetEdges(streetEdgesOf(source))
    {
        auto reader = SectionReader {source};

        for (auto& prism: source.prisms)
            sections.add(reader.sectionOf(prism));
    }

    Facade facadeAt(int wallIndex) const
    {
        auto& from = mesh.wallVertices[wallIndex * 4];
        auto& to = mesh.wallVertices[wallIndex * 4 + 1];
        return {{from.x, from.z}, {to.x, to.z}};
    }

    bool hasOfficeWalls() const
    {
        constexpr auto olderOffice = 4;
        constexpr auto midCenturyOffice = 6;
        constexpr auto curtainWall = 7;

        return source.type == olderOffice || source.type == midCenturyOffice
               || source.type == curtainWall;
    }

    bool continuesStreetFront(const Section& section, const Facade& facade) const
    {
        constexpr auto highestStart = 25.f;
        constexpr auto leastHeight = 2.06f;
        constexpr auto deepestSetback = 2.25f;
        auto leastWidth = hasOfficeWalls() ? 3.f : 2.f;

        return section.start < highestStart && section.height() > leastHeight
               && facade.width > leastWidth
               && runsAlongAny(facade, streetEdges, deepestSetback);
    }

    Frontage frontageOf(const Wall& wall,
                        const Section& section,
                        const Facade& facade) const
    {
        if (wall.ring != Wall::outlineRing)
            return Frontage::openSide;

        if (section.standsOnGround)
            return source.edgeFrontages[wall.edge];

        return continuesStreetFront(section, facade) ? Frontage::street
                                                     : Frontage::openSide;
    }

    WallRecord
        recordOf(int wallIndex, const Prism& prism, const Section& section) const
    {
        auto& wall = mesh.walls[wallIndex];
        auto facade = facadeAt(wallIndex);

        auto record = WallRecord {};
        record.building = source.buildingIndex;
        record.width = wall.width;
        record.frontage = frontageOf(wall, section, facade);

        if (!section.standsOnGround)
        {
            record.floorY = prism.bottom;
            record.rise = prism.top - prism.bottom;
            record.floors = (std::uint8_t) raisedFloors(section);
            record.startFloor = (std::int16_t) section.startFloor;
            return record;
        }

        auto storeys = GroundedStoreys {section.base,
                                        section.height(),
                                        source.building.groundStoreyHeight,
                                        section.storeys};

        if (record.frontage == Frontage::street)
            storeys.startAtKerb(terrain.heightAt(facade.kerb()));

        record.floorY = storeys.floorY;
        record.rise = storeys.rise;
        record.firstStorey = storeys.firstStorey;
        record.floors = (std::uint8_t) storeys.floors;
        record.startFloor = (std::int16_t) (section.storeys - storeys.floors);

        return record;
    }

    void addTo(eacp::Vector<WallRecord>& records) const
    {
        auto firstPart = (int) mesh.numParts - sections.size();
        auto part = -1;
        auto column = 0;

        for (auto index = records.size(); index < mesh.walls.size(); ++index)
        {
            auto& wall = mesh.walls[index];
            auto partOfWall = (int) wall.part - firstPart;

            if (partOfWall != part)
            {
                part = partOfWall;
                column = 0;
            }

            auto record = recordOf(index, source.prisms[part], sections[part]);
            record.startColumn = (std::uint16_t) column;
            records.add(record);

            column += numColumnsAcross(wall.width);
        }
    }

    const WallSource& source;
    const BuildingMesh& mesh;
    const World::Terrain& terrain;
    eacp::Vector<Facade> streetEdges;

    // One per prism.
    eacp::Vector<Section> sections;
};

Frontage frontageOfEdge(int street)
{
    constexpr auto noStreet = -1;

    if (street >= 0)
        return Frontage::street;

    return street == noStreet ? Frontage::openSide : Frontage::partyWall;
}

eacp::Vector<Facade> recordedFrontsOf(int bin, const World::Soho& soho)
{
    auto facades = eacp::Vector<Facade> {};

    for (auto* fronts: {&soho.heroes, &soho.lots})
        for (auto& front: *fronts)
            if (front.bin == bin)
                facades.add(facadeOf(front));

    return facades;
}
} // namespace

int numColumnsAcross(float wallWidth)
{
    constexpr auto columnWidth = 1.26f;
    return (int) std::ceil(wallWidth / columnWidth);
}

eacp::Vector<Frontage> edgeFrontagesOf(const World::Building& building)
{
    auto frontages = eacp::Vector<Frontage> {};
    frontages.reserve(building.edgeStreets.size());

    for (auto street: building.edgeStreets)
        frontages.add(frontageOfEdge(street));

    return frontages;
}

eacp::Vector<Frontage> sohoEdgeFrontagesOf(const World::Building& building,
                                           const World::Soho& soho)
{
    constexpr auto furthestFromRecordedFront = 3.f;

    auto fronts = recordedFrontsOf(building.bin, soho);
    auto frontages = eacp::Vector<Frontage> {};

    for (auto index = 0; index < building.outline.size(); ++index)
    {
        auto edge = edgeOf(building.outline, index);
        frontages.add(runsAlongAny(edge, fronts, furthestFromRecordedFront)
                          ? Frontage::street
                          : Frontage::partyWall);
    }

    if (std::ranges::find(frontages, Frontage::street) == frontages.end())
        std::ranges::fill(frontages, Frontage::openSide);

    return frontages;
}

void addWallRecords(eacp::Vector<WallRecord>& records,
                    const WallSource& source,
                    const BuildingMesh& mesh,
                    const World::Terrain& terrain)
{
    WallRecorder {source, mesh, terrain}.addTo(records);
}
} // namespace blendiny::Shapes
