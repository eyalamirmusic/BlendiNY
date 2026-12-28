#include "BuildingPrisms.h"

#include "BuildingLook.h"
#include "Rings.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace blendiny::Shapes
{
namespace
{
constexpr auto lowestPrismHeight = 0.1f;
constexpr auto sameTopTolerance = 0.001f;

struct Bounds
{
    explicit Bounds(const World::Ring& ring)
    {
        if (ring.empty())
            return;

        auto [left, right] = std::ranges::minmax(ring, {}, &World::PointXZ::x);
        auto [far, near] = std::ranges::minmax(ring, {}, &World::PointXZ::z);

        centre = {(left.x + right.x) * 0.5f, (far.z + near.z) * 0.5f};
        shortestSide = std::min(right.x - left.x, near.z - far.z);
    }

    World::PointXZ centre;
    float shortestSide = 0.f;
};

World::Ring scaledAround(World::PointXZ centre, World::Ring ring, float scale)
{
    for (auto& [x, z]: ring)
    {
        x = centre.x + (x - centre.x) * scale;
        z = centre.z + (z - centre.z) * scale;
    }

    return ring;
}

World::Ring wound(World::Ring ring, Winding winding)
{
    if (winding == Winding::reversed)
        std::ranges::reverse(ring);

    return ring;
}

Winding outlineWindingOf(const World::Ring& ring)
{
    return twiceSignedArea(ring) > 0.0 ? Winding::reversed : Winding::surveyed;
}

Winding holeWindingOf(const World::Ring& ring)
{
    return twiceSignedArea(ring) < 0.0 ? Winding::reversed : Winding::surveyed;
}

struct Setback
{
    // The proportion of the building's storeys below it.
    double height = 0.0;

    // The size of its outline next to the building's.
    float scale = 1.f;
};

using Setbacks = eacp::Vector<Setback>;

Setbacks setbacksOfType(int wallType)
{
    constexpr auto olderOffice = 4;
    constexpr auto postwarApartments = 5;
    constexpr auto midCenturyOffice = 6;
    constexpr auto curtainWall = 7;

    switch (wallType)
    {
        case olderOffice:
            return {{0.345, 0.84f}, {0.58, 0.7f}, {0.79, 0.57f}, {0.955, 0.42f}};
        case postwarApartments:
        case midCenturyOffice:
            return {{0.226, 0.82f}, {0.906, 0.72f}};
        case curtainWall:
            return {{0.204, 0.72f}};
        default:
            return {};
    }
}

Setbacks inferredSetbacksOf(const World::Building& building, const Bounds& bounds)
{
    constexpr auto highestWithout = 52.f;
    constexpr auto mostFloorsWithout = 12;
    constexpr auto widestWithout = 25.f;

    auto isLargeEnough = building.height > highestWithout
                         && building.floors > mostFloorsWithout
                         && bounds.shortestSide > widestWithout;

    if (!isLargeEnough || !building.holes.empty()
        || !isInside(building.outline, bounds.centre))
        return {};

    return setbacksOfType(wallTypeOf(building));
}

struct PrismBuilder
{
    void addSetbacks(const World::Building& building,
                     const Setbacks& setbacks,
                     World::PointXZ centre)
    {
        auto start = 0.f;
        auto floorsBelow = 0;
        auto scale = 1.f;

        auto addUpTo = [&](float top)
        {
            auto isSetback = scale < 1.f;
            auto numBefore = prisms.size();
            add(start,
                top,
                isSetback ? scaledAround(centre, building.outline, scale)
                          : building.outline,
                {});

            if (prisms.size() > numBefore)
                prisms.back().isInferredSetback = isSetback;

            start = top;
        };

        for (auto& setback: setbacks)
        {
            auto floors = (int) std::lround(building.floors * setback.height);
            floorsBelow = std::clamp(floors, floorsBelow + 1, building.floors - 1);

            auto ground = building.groundStoreyHeight;
            auto proportion =
                (float) (floorsBelow - 1) / (float) (building.floors - 1);
            addUpTo(ground + (building.height - ground) * proportion);
            scale = setback.scale;
        }

        addUpTo(building.height);
    }

    void add(float start,
             float top,
             const World::Ring& outline,
             const eacp::Vector<World::Ring>& holes,
             std::optional<int> surveySection = {})
    {
        start = std::max(start, clearance);

        if (top - start < lowestPrismHeight)
            return;

        auto& prism = prisms.create();
        prism.bottom = base + start;
        prism.top = base + top;
        prism.standsOnGround = start == 0.f;
        prism.surveySection = surveySection;
        prism.outlineWinding = outlineWindingOf(outline);
        prism.outline = wound(outline, prism.outlineWinding);
        prism.holes.reserve(holes.size());
        prism.holeWindings.reserve(holes.size());

        for (auto& hole: holes)
        {
            auto winding = prism.holeWindings.add(holeWindingOf(hole));
            prism.holes.add(wound(hole, winding));
        }
    }

    float base = 0.f;
    float clearance = 0.f;
    eacp::Vector<Prism> prisms;
};
} // namespace

float groundClearanceOf(int bin)
{
    switch (bin)
    {
        case 1012203:
            return 15.7f;
        case 1012223:
        case 1080359:
            return 14.9f;
        case 1012541:
            return 14.1f;
        default:
            return 0.f;
    }
}

eacp::Vector<Prism> prismsOf(const World::Building& building,
                             const World::Terrain& terrain)
{
    auto bounds = Bounds {building.outline};
    auto builder = PrismBuilder {
        terrain.heightAt(bounds.centre), groundClearanceOf(building.bin), {}};

    if (!building.roofSurvey || building.roofSurvey->empty())
    {
        auto setbacks = inferredSetbacksOf(building, bounds);

        if (setbacks.empty())
            builder.add(0.f, building.height, building.outline, building.holes);
        else
            builder.addSetbacks(building, setbacks, bounds.centre);

        return std::move(builder.prisms);
    }

    auto& survey = *building.roofSurvey;
    auto lowestTop =
        std::ranges::min_element(survey, {}, &World::RoofSection::top)->top;
    builder.add(0.f, lowestTop, building.outline, building.holes);

    for (auto index = 0; index < survey.size(); ++index)
    {
        auto& section = survey[index];
        auto isAboveMainPrism = section.top > lowestTop + sameTopTolerance;

        if (isAboveMainPrism && section.start != 0.f)
            builder.add(
                section.start, section.top, section.outline, section.holes, index);
    }

    return std::move(builder.prisms);
}
} // namespace blendiny::Shapes
