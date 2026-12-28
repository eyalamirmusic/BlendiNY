#include "Glass.h"

#include "FacadeFilter.h"
#include "WallShader.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
struct CurtainFinish
{
    explicit CurtainFinish(const BuildingFields& building)
        : finish(building.finish())
    {
    }

    Bool isFlush() const { return isFlushGlass(finish); }
    Bool hasFins() const { return finish == 1u || finish == 5u; }
    Bool isBronze() const { return finish == 2u || finish == 7u; }
    Bool hasLightFrames() const { return finish == 4u || finish == 6u; }

    UInt finish;
};

struct CoatingRow
{
    Vec3 tint;
    float reflectance;
};

constexpr auto clearGlass = CoatingRow {{.87f, .925f, .984f}, .155f};
constexpr auto bronzeOffice = CoatingRow {{.947f, .778f, .63f}, .151f};
constexpr auto greenOffice = CoatingRow {{.631f, .855f, .907f}, .183f};
constexpr auto blueOffice = CoatingRow {{.756f, .828f, .918f}, .165f};

constexpr auto curtainCoatings =
    std::array {CoatingRow {{.385f, .753f, .815f}, .323f},
                CoatingRow {{.702f, .81f, .88f}, .245f},
                CoatingRow {{.918f, .745f, .616f}, .205f},
                CoatingRow {{.438f, .643f, .779f}, .303f},
                CoatingRow {{.676f, .782f, .835f}, .201f},
                CoatingRow {{.665f, .785f, .827f}, .254f},
                CoatingRow {{.817f, .893f, .95f}, .185f},
                CoatingRow {{.822f, .682f, .539f}, .259f}};

// The glass of One World Trade Center, which no other building has. This and
// oneWorldTradeCoating() are from districts/oneworld.js.
constexpr auto oneWorldTradeGlass = 8u;

Float4 selectRow(const Bool& condition,
                 const CoatingRow& whenTrue,
                 const CoatingRow& whenFalse)
{
    return float4(selectColour(condition, whenTrue.tint, whenFalse.tint),
                  select(condition, whenTrue.reflectance, whenFalse.reflectance));
}

Float4 rowWhen(const Bool& condition, const CoatingRow& row, const Float4& other)
{
    return float4(select(condition, row.tint.x, other.x()),
                  select(condition, row.tint.y, other.y()),
                  select(condition, row.tint.z, other.z()),
                  select(condition, row.reflectance, other.w()));
}

Float3 colourWhen(const Bool& condition, const Vec3& colour, const Float3& other)
{
    return float3(select(condition, colour.x, other.x()),
                  select(condition, colour.y, other.y()),
                  select(condition, colour.z, other.z()));
}

Float3 mixTowards(const Float3& colour, const Vec3& target, float share)
{
    return float3(colour.x() * (1.f - share) + target.x * share,
                  colour.y() * (1.f - share) + target.y * share,
                  colour.z() * (1.f - share) + target.z * share);
}

Bool isBronzeOffice(const BuildingFields& building)
{
    return building.seed % 5u == 1u;
}

Float hashOf(const Float2& key)
{
    auto x = fract(key.x() * 0.1031f);
    auto y = fract(key.y() * 0.1030f);
    auto z = fract(key.x() * 0.0973f);
    auto mixed = x * (y + 33.33f) + y * (z + 33.33f) + z * (x + 33.33f);

    return fract((x + y + 2.f * mixed) * (z + mixed));
}

Float signedHighHalf(const UInt& word)
{
    auto high = word >> 16u;
    return toFloat(high) - select(high >= 0x8000u, 65536.f, 0.f);
}

Float3 mixColours(const Vec3& from, const Vec3& to, const Float& share)
{
    auto channel = [&](float start, float end)
    { return start + (end - start) * share; };

    return float3(
        channel(from.x, to.x), channel(from.y, to.y), channel(from.z, to.z));
}

// The tint and the reflectance.
Float4 oneWorldTradeCoating(const PaneSight& pane)
{
    constexpr auto eastTint = Vec3 {0.716f, 0.884f, 1.014f};
    constexpr auto westTint = Vec3 {0.902f, 0.951f, 0.954f};

    auto west = clamp(0.5f - 0.52f * pane.ray.x() + 0.32f * pane.ray.z(), 0.f, 1.f);
    auto upright = 1.f - smoothstep(0.014f, 0.044f, pane.normal.y());
    auto strength = 0.229f + 0.148f * west + 0.051f * upright;
    auto silver = 0.857f + 0.261f * upright + 0.068f * west;

    return float4(mixColours(eastTint, westTint, west), strength * silver);
}

Float upwardsShareOf(const PaneSight& pane)
{
    return max(pane.ray.y(), 0.f);
}

// Radiance, by height alone.
Float3 mirroredSky(const GlassCoating& coating, const PaneSight& pane)
{
    constexpr auto low = Vec3 {0.45f, 0.527f, 0.616f};
    constexpr auto overhead = Vec3 {0.141f, 0.337f, 0.719f};
    constexpr auto groundBelow = Vec3 {0.065f, 0.067f, 0.073f};
    constexpr auto groundFarAway = Vec3 {0.252f, 0.265f, 0.266f};

    auto height = pane.ray.y();
    auto sky = mixColours(low, overhead, upwardsShareOf(pane));
    auto ground =
        mixColours(groundBelow, groundFarAway, smoothstep(-0.61f, 0.02f, height));
    auto groundShare =
        (1.f - smoothstep(-0.114f, 0.027f, height)) * coating.mirrorsGround;

    return mix(sky, ground, groundShare);
}

// How much of a pane shows the walls across the street, and how much shows the open
// sky above them and above the skyline. The original draws those buildings; these
// are the means over the heights they can have.
struct MirroredShares
{
    explicit MirroredShares(const PaneSight& pane)
    {
        constexpr auto grazing = 0.13f;
        constexpr auto acrossTheStreet = 25.f;
        constexpr auto toTheSkyline = 110.f;

        auto lift = upwardsShareOf(pane);
        auto rise = pane.ray.y() / max(pane.facingEye, grazing);
        auto aboveWalls =
            smoothstep(18.f, 100.f, pane.heightAboveSea + rise * acrossTheStreet);
        auto aboveSkyline =
            smoothstep(42.f, 167.f, pane.heightAboveSea + rise * toTheSkyline);
        auto overhead = smoothstep(0.49f, 0.86f, lift);

        walls = (1.f - aboveWalls) * (1.f - overhead);
        sky = mix(aboveWalls * max(aboveSkyline, smoothstep(0.19f, 0.715f, lift)),
                  1.f,
                  overhead);
    }

    Float walls;
    Float sky;
};

// Radiance, by height and by compass direction.
Float3 mirroredCity(const GlassCoating& coating, const PaneSight& pane)
{
    constexpr auto eastOverMean = 0.35f / 0.69f;

    auto shares = MirroredShares {pane};
    auto wallLight = 1.f + shares.walls * eastOverMean * pane.normal.x();

    auto squared = pane.facingSun * pane.facingSun;
    auto toTheFourth = squared * squared;
    auto wideGlow = 0.39f * toTheFourth * toTheFourth;
    auto glow = (wideGlow + 3.62f * pow(pane.facingSun, 206.f)) * shares.sky;

    return mirroredSky(coating, pane) * wallLight
           + float3(glow, glow * 0.911f, glow * 0.81f);
}
} // namespace

PaneSight paneSightOf(const Float3& normal,
                      const Float3& towardsEye,
                      const Float3& towardsSun,
                      const Float& heightAboveSea)
{
    auto ray = reflect(-towardsEye, normal);

    return {normal,
            ray,
            clamp(dot(normal, towardsEye), 0.f, 1.f),
            clamp(dot(ray, towardsSun), 0.f, 1.f),
            heightAboveSea};
}

Bool isFlushGlass(const UInt& finish)
{
    return finish == 0u || finish == 3u || finish == oneWorldTradeGlass;
}

Bool isOffice(const BuildingFields& building)
{
    auto type = building.type();
    return type == olderOffice || type == midCenturyOffice || type == curtainWall;
}

GlassCoating glassCoatingOf(const BuildingFields& building, const PaneSight& pane)
{
    constexpr auto midCenturyGloss = 1.17f;

    auto type = building.type();
    auto isEven = building.seed % 2u == 0u;
    auto isBronze = isBronzeOffice(building);
    auto hasOfficeGlass = type == olderOffice || type == midCenturyOffice;
    auto isCurtain = type == curtainWall;

    auto row = selectRow(hasOfficeGlass, blueOffice, clearGlass);
    row = rowWhen(hasOfficeGlass && isEven, greenOffice, row);
    row = rowWhen(hasOfficeGlass && isBronze, bronzeOffice, row);

    for (auto index = std::size_t {0}; index < curtainCoatings.size(); ++index)
        row = rowWhen(isCurtain && building.finish() == (unsigned) index,
                      curtainCoatings[index],
                      row);

    auto isOneWorldTrade = isCurtain && building.finish() == oneWorldTradeGlass;
    row = select(isOneWorldTrade, oneWorldTradeCoating(pane), row);

    return {row.xyz(),
            row.w() * select(type == midCenturyOffice, midCenturyGloss, 1.f),
            select(isOneWorldTrade, 1.f, 0.f)};
}

CurtainWallDesign curtainWallDesignOf(const FacadeLayout& layout,
                                      const BuildingFields& building)
{
    auto finish = CurtainFinish {building};
    auto isCurtain = building.type() == curtainWall;

    auto baysApart =
        select(finish.finish == 4u,
               5.f,
               select(finish.finish == 3u, 6.f, 3.f + toFloat(building.seed % 3u)));
    auto halfWidth = select(
        finish.hasLightFrames(), 0.254f, select(finish.hasFins(), 0.127f, 0.061f));
    auto strength = select(
        finish.hasLightFrames(), 0.95f, select(finish.isFlush(), 0.29f, 0.68f));
    auto gloss = select(finish.isFlush(),
                        0.82f,
                        select(finish.hasLightFrames(),
                               0.19f,
                               select(finish.hasFins(), 0.62f, 0.51f)));

    return {layout.bayWidth * baysApart,
            halfWidth,
            select(isCurtain, strength, 0.f),
            select(isCurtain, gloss, 0.f)};
}

Float3 metalColourOf(const BuildingFields& building)
{
    constexpr auto bronze = Vec3 {0.141f, 0.1f, 0.069f};
    constexpr auto dark = Vec3 {0.093f, 0.122f, 0.138f};
    constexpr auto enamel = Vec3 {0.504f, 0.505f, 0.478f};
    constexpr auto aluminium = Vec3 {0.249f, 0.257f, 0.264f};

    auto finish = CurtainFinish {building};
    auto isCurtain = building.type() == curtainWall;
    auto isBronze =
        (isCurtain && finish.isBronze()) || (!isCurtain && isBronzeOffice(building));

    auto metal = selectColour(isBronze, bronze, dark);
    metal = colourWhen(isCurtain && finish.hasFins(), aluminium, metal);
    return colourWhen(isCurtain && finish.hasLightFrames(), enamel, metal);
}

Float3 sashColourOf(const BuildingFields& building)
{
    constexpr auto paintedTimber = Vec3 {0.239f, 0.224f, 0.196f};
    constexpr auto darkTimber = Vec3 {0.031f, 0.029f, 0.026f};

    auto isPainted = fract(toFloat(building.seed) * 0.0275f) > 0.61f;

    return select(isOffice(building),
                  metalColourOf(building),
                  selectColour(isPainted, paintedTimber, darkTimber));
}

Float3 trimColourOf(const BuildingFields& building, const Float3& palette)
{
    constexpr auto limestone = Vec3 {0.586f, 0.497f, 0.392f};
    constexpr auto concrete = Vec3 {0.361f, 0.354f, 0.334f};
    constexpr auto castStone = Vec3 {0.38f, 0.337f, 0.258f};
    constexpr auto castIron = Vec3 {0.51f, 0.467f, 0.413f};

    auto type = building.type();
    auto isBrick = building.tint() <= 15u;

    auto trim = select(isBrick,
                       mixTowards(palette, limestone, 0.74f),
                       mixTowards(palette, limestone, 0.18f));
    trim = select(type == olderOffice && isBrick, mix(trim, palette, 0.49f), trim);
    trim = select(type == loft && building.tint() >= 28u,
                  mixTowards(palette, castIron, 0.12f),
                  trim);
    trim = select(type == apartments, mixTowards(palette, castStone, 0.45f), trim);

    return select(
        type == midCenturyOffice, mixTowards(palette, concrete, 0.38f), trim);
}

Float2 paneKeyOf(const WallFields& wall, const BuildingFields& building)
{
    auto startColumn = toFloat(wall.startColumnAndFloor & 0xffffu);
    auto startFloor = signedHighHalf(wall.startColumnAndFloor);

    return float2(startColumn + toFloat(building.seed) * 0.017f,
                  startFloor + toFloat(building.seed % 101u));
}

Float paneRandom(const Float2& firstPane,
                 const FacadeLayout& layout,
                 const FacadePlace& place)
{
    constexpr auto startsFading = 0.3f;
    constexpr auto isGone = 0.9f;
    constexpr auto apart = 82.f;

    auto key = float2(firstPane.y() + place.row + apart,
                      firstPane.x() + place.column + apart);
    auto panesInPixel = max(place.pixelWidth / layout.bayWidth,
                            place.pixelHeight / place.storeyHeight);

    return mix(hashOf(key), 0.5f, smoothstep(startsFading, isGone, panesInPixel));
}

Float3 glassRadiance(const GlassCoating& coating,
                     const Float3& interior,
                     const PaneSight& pane)
{
    auto grazing = 1.f - pane.facingEye;
    auto fresnel = grazing * grazing * grazing * grazing;

    return interior * (1.f - 0.61f * fresnel)
           + mirroredCity(coating, pane) * coating.tint
                 * (coating.reflectance + 0.43f * fresnel);
}

Float uprightCoverage(const FacadeLayout& layout,
                      const CurtainWallDesign& design,
                      const FacadePlace& place)
{
    constexpr auto endPost = 0.17f;

    auto halfPitch = design.uprightPitch * 0.5f;
    auto lengthBefore = [&](const Float& along)
    {
        return openLengthBefore(along + halfPitch,
                                design.uprightPitch,
                                halfPitch - design.uprightHalfWidth,
                                design.uprightHalfWidth * 2.f);
    };

    auto span = FilterSpan {
        place.along, place.pixelWidth, design.uprightPitch, layout.width};
    auto toEnd = min(place.along, layout.width - place.along);
    auto atEnds = clamp((endPost - toEnd) / place.pixelWidth + 0.5f, 0.f, 1.f)
                  * min(endPost / place.pixelWidth, 1.f);

    return select(place.isGroundStorey,
                  0.f,
                  max(span.average(lengthBefore), atEnds) * design.uprightStrength);
}

Float3 spandrelRadiance(const GlassCoating& coating,
                        const CurtainWallDesign& design,
                        const PaneSight& pane)
{
    auto aboveNeighbours = smoothstep(6.f, 86.f, pane.heightAboveSea);
    auto openness =
        mix(0.145f,
            0.94f,
            smoothstep(0.f, 0.625f, upwardsShareOf(pane) + 0.43f * aboveNeighbours));

    return mirroredSky(coating, pane) * coating.tint
           * (coating.reflectance * design.spandrelGloss * openness);
}

Float belowTransom(const FacadeLayout& layout,
                   const FacadeOpening& opening,
                   const FacadePlace& place)
{
    auto mean = (curtainWallTransom - opening.sill)
                / max(opening.head - opening.sill, 0.01f);
    auto toTransom = layout.upperStorey * curtainWallTransom - place.upStorey;
    auto share = clamp(toTransom / place.pixelHeight + 0.5f, 0.f, 1.f);
    auto pixelsShare = place.pixelHeight / place.storeyHeight;

    return select(place.isGroundStorey,
                  0.f,
                  mix(share, mean, smoothstep(0.2f, 0.7f, pixelsShare)));
}
} // namespace blendiny::Render
