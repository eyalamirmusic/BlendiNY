#include "WallShader.h"

#include "VertexDecoding.h"

#include <array>
#include <cstddef>

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
constexpr auto typeColours = std::array {0x1f77b4u,
                                         0xff7f0eu,
                                         0x2ca02cu,
                                         0xd62728u,
                                         0x9467bdu,
                                         0x8c564bu,
                                         0xe377c2u,
                                         0x7f7f7fu,
                                         0xbcbd22u,
                                         0x17becfu};

constexpr auto frontageColours = std::array {0xd62728u, 0x1f77b4u, 0x2ca02cu};

template <typename Record, auto Member>
constexpr auto offsetInShader = StructLayout<Record>::template offsetOf<Member>();

static_assert(StructLayout<WallFields>::stride == sizeof(WallRecord));
static_assert(offsetInShader<WallFields, &WallFields::firstStorey>
              == offsetof(WallRecord, firstStorey));
static_assert(offsetInShader<WallFields, &WallFields::floorsAndFrontage>
              == offsetof(WallRecord, floors));
static_assert(offsetInShader<WallFields, &WallFields::startColumnAndFloor>
              == offsetof(WallRecord, startColumn));
static_assert(offsetInShader<WallFields, &WallFields::elevation>
              == offsetof(WallRecord, elevation));

static_assert(StructLayout<BuildingFields>::stride == sizeof(BuildingRecord));
static_assert(offsetInShader<BuildingFields, &BuildingFields::typeTintAndFinish>
              == offsetof(BuildingRecord, type));
static_assert(offsetInShader<BuildingFields, &BuildingFields::colour>
              == offsetof(BuildingRecord, colour));

UInt byteOf(const UInt& word, unsigned index)
{
    return (word >> (index * 8u)) & 0xffu;
}
} // namespace

Color wallTypeColour(int type)
{
    return Color::fromRGB(typeColours.at((std::size_t) type));
}

Color wallFrontageColour(int frontage)
{
    return Color::fromRGB(frontageColours.at((std::size_t) frontage));
}

Color windowPartColour(WindowPart part)
{
    constexpr auto greys = std::array {0xbcbcbcu, 0x909090u, 0x606060u, 0x303030u};
    return Color::fromRGB(greys.at((std::size_t) part));
}

Color trimPartColour(TrimPart part)
{
    constexpr auto greys = std::array {0x9c9c9cu, 0x707070u, 0x484848u, 0x202020u};
    return Color::fromRGB(greys.at((std::size_t) part));
}

UInt WallFields::floors() const
{
    return byteOf(floorsAndFrontage, 0u);
}

UInt WallFields::frontage() const
{
    return byteOf(floorsAndFrontage, 1u);
}

UInt BuildingFields::type() const
{
    return byteOf(typeTintAndFinish, 0u);
}

UInt BuildingFields::tint() const
{
    return byteOf(typeTintAndFinish, 1u);
}

UInt BuildingFields::finish() const
{
    return byteOf(typeTintAndFinish, 2u);
}

UInt BuildingFields::strips() const
{
    return byteOf(typeTintAndFinish, 3u);
}

WallShader::WallShader(WallColours coloursToUse)
    : colours(coloursToUse)
{
    if (showsMaterial())
        material.load();

    compile();
}

void WallShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, viewProjection, eye, walls, buildings)
    light.visit(visitor);
    shadow.visit(visitor);

    if (showsMaterial())
        material.visit(visitor);
}

void WallShader::define()
{
    // Keeps the shadows of cornices short where the sun only grazes.
    constexpr auto leastFacingSun = 0.26f;

    auto position = vertexInput(&WallVertex::position);
    auto normal = vertexInput(&WallVertex::normal);
    WallFields wallRecord = walls[vertexInput(&WallVertex::wall)];
    auto wall = flatVarying(wallRecord);
    auto building = flatVarying(buildings[wallRecord.building]);

    auto clipPosition = viewProjection * float4(position, 1.f);
    setPosition(clipPosition);

    auto surfaceNormal =
        varying(normalFromOctahedral(normal), Interpolation::flat());
    auto viewDepth = varying(clipPosition.w());
    auto place = varying(position);
    auto sunVisibility =
        shadow.sunVisibility(*this, place, surfaceNormal, light.towardsSun);

    auto along = varying(vertexInput(&WallVertex::along));
    auto pointOnWall = float2(along, place.y() - wall.floorY);
    const Float4& eyePlace = eye;
    auto towardsEye = normalize(eyePlace.xyz() - place * eyePlace.w());
    auto facingSun = max(dot(surfaceNormal, light.towardsSun), 0.f);
    const Float3& towardsSun = light.towardsSun;
    auto sun = SunOnWall {towardsSun.y() / max(facingSun, leastFacingSun),
                          facingSun * sunVisibility};
    auto onCourses = CoursedPlace {
        float2(place.x() * surfaceNormal.z() - place.z() * surfaceNormal.x(),
               place.y()),
        var(dfdx(pointOnWall)).get(),
        var(dfdy(pointOnWall)).get()};
    auto sight = Sight {surfaceNormal, towardsEye, place.y(), sun, onCourses};
    auto surface = surfaceOf(wall, building, pointOnWall, sight);

    auto radiance =
        light.diffuse(surface.albedo, surfaceNormal, sunVisibility) + surface.glow;

    setFragment(float4(light.throughAir(radiance, place, viewDepth), 1.f));
}

WallFields WallShader::flatVarying(const WallFields& wall)
{
    auto lengths =
        varying(float4(wall.width, wall.floorY, wall.rise, wall.firstStorey),
                Interpolation::flat());

    auto passed = WallFields {};
    passed.building = varying(wall.building);
    passed.width = lengths.x();
    passed.floorY = lengths.y();
    passed.rise = lengths.z();
    passed.firstStorey = lengths.w();
    passed.floorsAndFrontage = varying(wall.floorsAndFrontage);
    passed.startColumnAndFloor = varying(wall.startColumnAndFloor);
    passed.elevation = varying(wall.elevation);

    return passed;
}

BuildingFields WallShader::flatVarying(const BuildingFields& building)
{
    auto passed = BuildingFields {};
    passed.seed = varying(building.seed);
    passed.typeTintAndFinish = varying(building.typeTintAndFinish);
    passed.exposure = varying(building.exposure);
    passed.colour = varying(building.colour);

    return passed;
}

WallShader::Surface WallShader::surfaceOf(const WallFields& wall,
                                          const BuildingFields& building,
                                          const Float2& pointOnWall,
                                          const Sight& sight)
{
    auto noGlow = constantAlbedo({});

    if (colours == WallColours::type)
        return {typeColour(building), noGlow};

    if (colours == WallColours::frontage)
        return {frontageColour(wall), noGlow};

    auto facade = facadeOf(wall, building, pointOnWall, sight);

    if (colours == WallColours::windows)
        return {windowColours(facade), noGlow};

    if (colours == WallColours::trim)
        return {trimColours(facade), noGlow};

    return buildingSurface(wall, building, facade, sight);
}

WallShader::Facade WallShader::facadeOf(const WallFields& wall,
                                        const BuildingFields& building,
                                        const Float2& pointOnWall,
                                        const Sight& sight)
{
    constexpr auto mostGrazing = 0.13f;

    auto facade = Facade {};
    facade.layout = facadeLayoutOf(wall, building);
    facade.opening = facadeOpeningOf(wall, building);
    facade.place = facadePlaceOf(facade.layout, pointOnWall.x(), pointOnWall.y());

    facade.ground = groundSharesOf(facade.layout,
                                   facade.opening,
                                   groundStoreyOf(building, facade.layout),
                                   facade.place);

    auto upperBay =
        BayDesign {facade.opening, windowDesignOf(building, facade.opening)};
    auto bay = bayDesignOf(building, facade.layout, upperBay, facade.ground);

    auto& normal = sight.normal;
    auto& towardsEye = sight.towardsEye;
    auto alongWall = float3(normal.z(), constant(0.f), -normal.x());
    auto slope = float2(dot(towardsEye, alongWall), towardsEye.y())
                 / max(dot(normal, towardsEye), mostGrazing);

    auto trim = trimDesignOf(
        building, facade.layout, bay.opening, facade.ground, facade.place);
    auto corners = archCorners(facade.layout, bay.opening, trim, facade.place);

    facade.windows = behindArch(
        windowCoverage(facade.layout, bay.opening, bay.window, facade.place, slope),
        corners);
    facade.trim = trimCoverage(
        facade.layout, bay.opening, trim, corners, facade.windows, facade.place);
    facade.cornice = corniceCoverage(
        building, facade.layout, facade.opening, facade.place, sight.sun);

    facade.strip = windowStripOf(wall, building, facade.layout);
    facade.stripParts = stripCoverage(
        *this, facade.strip, facade.layout, facade.ground, facade.place);
    replaceWithStrip(facade.stripParts, facade.windows, facade.trim, facade.cornice);

    return facade;
}

WallShader::Surface WallShader::buildingSurface(const WallFields& wall,
                                                const BuildingFields& building,
                                                const Facade& facade,
                                                const Sight& sight)
{
    constexpr auto coolOffice = Vec3 {0.011f, 0.015f, 0.019f};
    constexpr auto warmOffice = Vec3 {0.039f, 0.03f, 0.021f};
    constexpr auto room = Vec3 {0.017f, 0.019f, 0.021f};
    constexpr auto sunlitRecess = 0.82f;
    constexpr auto shadedRecess = 0.06f;

    auto& [layout,
           opening,
           place,
           ground,
           windows,
           dressings,
           cornice,
           strip,
           stripParts] = facade;

    auto [backing, trim, sash, foundation] =
        paintsOf(wall, building, place, sight.onCourses);
    auto masonry = mix(backing, trim, groundTrimShare(building, ground));
    auto office = select(isOffice(building), 1.f, 0.f);
    auto firstPane = paneKeyOf(wall, building);
    auto pane = paneSightOf(
        sight.normal, sight.towardsEye, light.towardsSun, sight.heightAboveSea);
    auto coating = glassCoatingOf(building, pane);
    auto curtain = curtainWallDesignOf(layout, building);
    auto stripColours = stripColoursOf(*this, strip);

    auto recess = [&](const Float& share)
    { return mix(masonry * 0.48f, trim * 0.67f, share); };

    auto fromAbove = sight.towardsEye.y() > 0.f;
    auto wallShare = 1.f - windows.whole();
    auto albedo =
        masonry * dressings.backing + trim * dressings.trim
        + metalColourOf(building) * dressings.metal
        + recess(select(fromAbove, sunlitRecess, shadedRecess)) * windows.sill
        + recess(constant(shadedRecess)) * windows.jamb + sash * windows.frame
        + stripColours.frame * stripParts.frame + stripColours.bars * stripParts.bars
        + stripColours.spandrel * stripParts.spandrel;

    auto random =
        paneRandom(firstPane, strip.paneLayout(layout), strip.panePlace(place));
    auto officeInterior =
        mix(constantAlbedo(coolOffice), constantAlbedo(warmOffice), random);
    auto interior = mix(constantAlbedo(room), officeInterior, office);

    auto isCurtain = select(curtain.spandrelGloss > 0.f, 1.f, 0.f);
    auto opaque = belowTransom(layout, opening, place) * isCurtain;
    interior = interior * (1.f - 0.81f * opaque);
    coating.reflectance = coating.reflectance * (1.f - 0.28f * opaque);

    auto spandrels =
        spandrelRadiance(coating, curtain, pane)
        * select(place.isGroundStorey || opening.width <= 0.f, 0.f, 1.f);

    coating.reflectance = mix(coating.reflectance,
                              frontReflectance(building),
                              ground.drawnStorey * ground.drawnFront);
    auto glow = glassRadiance(coating, interior, pane) * windows.glass
                + spandrels * wallShare;

    auto uprights =
        select(opening.width > 0.f, uprightCoverage(layout, curtain, place), 0.f);
    albedo = mix(albedo, masonry * (0.82f + 0.19f * sight.sun.facing), uprights);
    glow = glow * (1.f - uprights);

    albedo = (albedo * (1.f - cornice.whole - cornice.shade) + trim * cornice.trim)
             * skyAccess(opening, place, sight.heightAboveSea);
    glow = glow * (1.f - cornice.whole);

    auto buried = foundationCoverage(layout, place);

    return {mix(albedo, foundation, buried), glow * (1.f - buried)};
}

Float3 WallShader::windowColours(const Facade& facade)
{
    auto& windows = facade.windows;
    auto stripFrames = facade.stripParts.frame + facade.stripParts.bars;
    auto colour = [&](WindowPart part)
    { return constantColour(windowPartColour(part)); };

    return colour(WindowPart::wall) * (1.f - windows.whole() - stripFrames)
           + colour(WindowPart::recess) * (windows.sill + windows.jamb)
           + colour(WindowPart::frame) * (windows.frame + stripFrames)
           + colour(WindowPart::glass) * windows.glass;
}

Float3 WallShader::trimColours(const Facade& facade)
{
    auto& trim = facade.trim;
    auto& strip = facade.stripParts;
    auto stripMetal = strip.frame + strip.bars + strip.spandrel;
    auto colour = [&](TrimPart part)
    { return constantColour(trimPartColour(part)); };

    auto belowCornice = colour(TrimPart::trim) * trim.trim
                        + colour(TrimPart::backing) * trim.backing
                        + colour(TrimPart::metal) * (trim.metal + stripMetal)
                        + colour(TrimPart::window) * facade.windows.whole();

    auto& cornice = facade.cornice;
    return belowCornice * (1.f - cornice.whole - cornice.shade)
           + colour(TrimPart::trim) * cornice.trim;
}

WallShader::Paints WallShader::paintsOf(const WallFields& wall,
                                        const BuildingFields& building,
                                        const FacadePlace& place,
                                        const CoursedPlace& onCourses)
{
    constexpr auto foundation = Vec3 {0.0885f, 0.0836f, 0.075f};

    auto backings = cleanBackings(building);
    auto masonry = masonryColour(wall, building, backings);
    auto paints = Paints {masonry,
                          trimColourOf(building, masonry),
                          sashColourOf(building),
                          constantAlbedo(foundation)};

    if (showsMaterial())
    {
        auto weathering = material.weatheringAt(building, place);
        auto weathered = weatheredBackings(backings, building, place, weathering);
        weathered.masonry =
            material.scans.laidOver(*this,
                                    weathered.masonry,
                                    backings.masonry * weathering.variation,
                                    building,
                                    onCourses);

        paints.masonry = masonryColour(wall, building, weathered);
        paints.trim = paints.trim * weathering.variation;
        paints.sash = paints.sash * weathering.variation;
        paints.foundation = paints.foundation * weathering.variation;
    }

    return paints;
}

WallBackings WallShader::cleanBackings(const BuildingFields& building)
{
    constexpr auto panels = Vec3 {0.379f, 0.371f, 0.348f};
    constexpr auto panelShare = 0.62f;

    auto palette = linearFromSrgb(unpackUnorm8x4(building.colour).xyz());
    return {palette,
            metalColourOf(building),
            mix(palette, constantAlbedo(panels), panelShare)};
}

Float3 WallShader::masonryColour(const WallFields& wall,
                                 const BuildingFields& building,
                                 const WallBackings& backings)
{
    constexpr auto exposure = Vec3 {0.78f, 0.752f, 0.71f};

    auto type = building.type();
    auto blank = select(type == midCenturyOffice || type == curtainWall,
                        backings.panels,
                        backings.masonry * constantAlbedo(exposure));

    auto front = select(type == curtainWall, backings.metal, backings.masonry);

    return select(isBlankWall(wall), blank, front);
}

Float3 WallShader::typeColour(const BuildingFields& building)
{
    auto type = building.type();
    auto colour = constantColour(wallTypeColour(0));

    for (auto index = 1; index < (int) typeColours.size(); ++index)
        colour = select(
            type == (unsigned) index, constantColour(wallTypeColour(index)), colour);

    return colour;
}

Float3 WallShader::frontageColour(const WallFields& wall)
{
    auto frontage = wall.frontage();
    auto colour = constantColour(wallFrontageColour(0));

    for (auto index = 1; index < (int) frontageColours.size(); ++index)
        colour = select(frontage == (unsigned) index,
                        constantColour(wallFrontageColour(index)),
                        colour);

    return colour;
}

Float3 WallShader::constantColour(const Color& srgb)
{
    return linearFromSrgb(
        float3(constant(srgb.r), constant(srgb.g), constant(srgb.b)));
}

Float3 WallShader::constantAlbedo(const Vec3& linear)
{
    return float3(constant(linear.x), constant(linear.y), constant(linear.z));
}
} // namespace blendiny::Render
