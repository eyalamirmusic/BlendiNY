#include "Offscreen.h"

#include <blendiny/Render/WallRenderer.h>

#include <array>
#include <cmath>

using namespace nano;

namespace FacadeTests
{
using namespace RenderTests;
using namespace blendiny::Render;
using eacp::Maths::Vec2;

namespace
{
constexpr auto tenement = 1;
constexpr auto rowHouse = 2;
constexpr auto oldOffice = 4;
constexpr auto glassTower = 7;

constexpr auto partyWall = std::uint8_t {0};
constexpr auto openSide = std::uint8_t {1};
constexpr auto street = std::uint8_t {2};

// Leaves the bay width of the building's type as it is.
constexpr auto plainSeed = 3u;

constexpr auto east = Vec3 {1.f, 0.f, 0.f};
const auto palette = Color::fromRGB(0xbcbcbc);

// Dark, in air that hides nothing.
Light clearDarkness()
{
    auto light = Light {};
    light.horizonFadeStart = 1'000.f;
    light.horizonFadeEnd = 2'000.f;
    return light;
}

WallRecord streetWall(float width, float rise, int floors, float firstStorey = 0.f)
{
    auto wall = WallRecord {};
    wall.width = width;
    wall.rise = rise;
    wall.floors = (std::uint8_t) floors;
    wall.firstStorey = firstStorey;
    wall.frontage = street;
    return wall;
}

BuildingRecord buildingOf(int type, unsigned seed = plainSeed)
{
    auto building = BuildingRecord {};
    building.seed = seed;
    building.type = (std::uint8_t) type;
    building.colour =
        eacp::GPU::UNorm8x4::fromFloats(palette.r, palette.g, palette.b, palette.a);
    return building;
}

// A wall that starts at `from`, and reaches `buried` metres below its first storey.
void addWall(WallMesh& mesh,
             const WallRecord& record,
             const Vec3& from,
             const Vec3& normal,
             float buried = 0.f)
{
    const auto wall = WallIndex {(std::uint32_t) mesh.walls.size()};
    const auto first = (std::uint32_t) mesh.vertices.size();
    const auto direction = cross(upwards, normal);

    auto corner = [&](float along, float up)
    {
        const auto position =
            from + direction * along + upwards * (record.floorY + up);
        mesh.vertices.add({position, along, packedNormal(normal), wall});
        mesh.bounds.include(position);
    };

    corner(0.f, -buried);
    corner(record.width, -buried);
    corner(record.width, record.rise);
    corner(0.f, record.rise);

    mesh.indices.add({first, first + 1, first + 2, first, first + 2, first + 3});
    mesh.walls.add(record);
}

WallMesh meshOf(const WallRecord& record,
                int type,
                float buried = 0.f,
                unsigned seed = plainSeed)
{
    auto mesh = WallMesh {};
    mesh.buildings.add(buildingOf(type, seed));
    addWall(mesh, record, {}, south, buried);
    return mesh;
}

// Without perspective, so without fog.
Mat4 viewOf(const Vec3& centre, const Vec3& direction, float width, float height)
{
    constexpr auto distance = 500.f;
    return Mat4::orthographic(-width / 2.f,
                              width / 2.f,
                              -height / 2.f,
                              height / 2.f,
                              1.f,
                              2.f * distance)
           * Mat4::lookAt(centre - direction * distance, centre, upwards);
}

struct FacadeView final : eacp::GPU::GPUView
{
    FacadeView(int samples,
               const WallMesh& mesh,
               WallColours colours = WallColours::building)
        : walls(samples, colours)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});
        walls.add(mesh);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        {
            auto pass = scene.beginPass(frame, {});
            walls.draw(pass, viewProjection);
        }

        scene.present(frame);
    }

    // Shows this rectangle of a wall that starts at the origin and faces south.
    Image imageOf(float centreAlong, float centreUp, float width, float height)
    {
        return imageThrough(
            viewOf({centreAlong, centreUp, 0.f}, north, width, height));
    }

    Image imageThrough(const Mat4& view)
    {
        viewProjection = view;
        auto image = renderToImage(1.f);
        check(image.isValid());
        return image;
    }

    WallRenderer walls;
    SceneTarget scene;
    Mat4 viewProjection;
};

bool isOpening(const Color& pixel, const Color& wall)
{
    return pixel.g < wall.g * 0.6f;
}

bool isSame(const Color& a, const Color& b)
{
    constexpr auto oneStep = 1.01f / 255.f;
    return eacp::Testing::isNearColor(a, b, oneStep);
}

template <typename Visit>
void forEachPixel(const Visit& visit)
{
    for (auto y = 0; y < imageSize; ++y)
        for (auto x = 0; x < imageSize; ++x)
            visit(x, y);
}

bool isPlain(const Image& image)
{
    auto plain = !isUntouched(image.at(middle, middle));

    forEachPixel([&](int x, int y)
                 { plain &= isSame(image.at(x, y), image.at(middle, middle)); });

    return plain;
}

int openingsInRow(const Image& image, int y)
{
    auto openings = 0;
    auto wasOpening = false;

    for (auto x = 0; x < imageSize; ++x)
    {
        const auto isOpen = isOpening(image.at(x, y), image.at(0, y));
        openings += isOpen && !wasOpening ? 1 : 0;
        wasOpening = isOpen;
    }

    return openings;
}

void checkBays(int samples, const WallRecord& wall, int expectedBays)
{
    auto view = FacadeView {samples, meshOf(wall, rowHouse)};
    const auto halfUp = wall.rise * 0.5f;
    const auto image =
        view.imageOf(wall.width * 0.5f, halfUp, wall.width, wall.rise);

    check(openingsInRow(image, middle) == expectedBays);

    for (auto x = 0; x < middle; ++x)
        check(eacp::Testing::isNearColor(image.at(x, middle),
                                         image.at(imageSize - 1 - x, middle)));
}

// Turns a pixel of a south wall back into its linear albedo, as a share of the
// palette colour's.
struct AlbedoScale
{
    explicit AlbedoScale(OffscreenView& view)
    {
        auto ramp = Mesh {};
        const auto half = 0.5f;
        const auto bottomLeft =
            ramp.addVertex({-half, -half, 0.f}, south, Color::black());
        const auto bottomRight = ramp.addVertex({half, -half, 0.f}, south, palette);
        const auto topRight = ramp.addVertex({half, half, 0.f}, south, palette);
        const auto topLeft =
            ramp.addVertex({-half, half, 0.f}, south, Color::black());
        ramp.addTriangle(bottomLeft, bottomRight, topRight);
        ramp.addTriangle(bottomLeft, topRight, topLeft);

        view.renderer.add(ramp);
        view.viewProjection = viewOf({}, north, 1.f, 1.f);
        const auto image = view.imageNow();

        for (auto x = 0; x < imageSize; ++x)
            shown[(std::size_t) x] = image.at(x, middle).g;

        check(std::ranges::is_sorted(shown));
    }

    // The bright end rises by less than an 8-bit step a pixel, so neighbours can be
    // equal: the middle of such a run is its share.
    float shareOf(const Color& pixel) const
    {
        const auto equals = std::ranges::equal_range(shown, pixel.g);
        const auto numDarker = (float) (equals.begin() - shown.begin());

        if (!equals.empty())
            return (numDarker + (float) equals.size() * 0.5f) / (float) imageSize;

        if (equals.begin() == shown.begin())
            return 0.f;

        if (equals.begin() == shown.end())
            return 1.f;

        const auto low = *std::prev(equals.begin());
        const auto high = *equals.begin();

        return (numDarker - 0.5f + (pixel.g - low) / (high - low))
               / (float) imageSize;
    }

    std::array<float, imageSize> shown {};
};

struct Brightness
{
    float mean = 0.f;
    float spread = 0.f;
};

Brightness brightnessOf(const Image& image, const AlbedoScale& scale)
{
    auto sum = 0.f;
    auto lowest = 1.f;
    auto highest = 0.f;

    forEachPixel(
        [&](int x, int y)
        {
            const auto share = scale.shareOf(image.at(x, y));
            sum += share;
            lowest = std::min(lowest, share);
            highest = std::max(highest, share);
        });

    return {sum / (float) (imageSize * imageSize), highest - lowest};
}

float albedoOf(const Color& colour)
{
    auto linear = [](float srgb)
    { return std::pow((srgb + 0.055f) / 1.055f, 2.4f); };

    return linear(colour.g) / linear(palette.g);
}

// How far below its crown an arch is.
float archDrop(float fromMiddle, float halfWidth, float rise)
{
    const auto share = fromMiddle / halfWidth;
    return rise * (1.f - std::sqrt(std::max(1.f - share * share, 0.f)));
}

// Windows as Docs/Port describes them, worked out at single points. Shares are of
// the bay, the storey or the window, and lengths are in metres.
struct ReferenceWindow
{
    float albedoAt(float along, float up, const Vec2& slope) const
    {
        return albedoOf(windowPartColour(partAt(along, up, slope)));
    }

    bool hasArches() const { return archRise > 0.f; }

    // The rise of an arch, given how strongly its type curves them.
    float riseOf(float curve) const
    {
        return std::min(0.42f * width * bay, 0.3f * (head - sill) * storey) * curve;
    }

    WindowPart partAt(float along, float up, const Vec2& slope) const
    {
        const auto column = std::floor(along / bay);
        const auto x = along - (column + 0.5f * (1.f - width)) * bay;
        const auto y = up - (std::floor(up / storey) + sill) * storey;
        const auto size = Vec2 {width * bay, (head - sill) * storey};

        if (x < 0.f || y < 0.f || x > size.x || y > size.y)
            return WindowPart::wall;

        if (y > size.y - archDrop(x - size.x * 0.5f, size.x * 0.5f, archRise))
            return WindowPart::wall;

        const auto onGlassX = x - std::clamp(slope.x * relief, -size.x, size.x);
        const auto onGlassY = y - std::clamp(slope.y * relief, -size.y, size.y);

        if (std::min(onGlassX, size.x - onGlassX) < gap
            || std::min(onGlassY, size.y - onGlassY) < gap)
            return WindowPart::recess;

        const auto isLeft = ((int) column + (int) seed) % 2 == 0;
        const auto hand = isLeft ? onGlassX : size.x - onGlassX;
        const auto hasLevelBars = divider == 0.f || hand < 0.342f * size.x;

        const auto isFrame =
            isOnLine(onGlassX, size.x / panesAcross, uprightBar)
            || (divider > 0.f && std::abs(hand - 0.342f * size.x) < divider)
            || (hasLevelBars && isOnLine(onGlassY, size.y / panesUp, levelBar))
            || std::abs(onGlassY - extraBarAt * size.y) < extraBar;

        return isFrame ? WindowPart::frame : WindowPart::glass;
    }

    static bool isOnLine(float distance, float pitch, float halfWidth)
    {
        return std::abs(distance - std::round(distance / pitch) * pitch) < halfWidth;
    }

    int type = 0;
    unsigned seed = plainSeed;

    float bay = 1.f;
    float width = 1.f;
    float sill = 0.f;
    float head = 1.f;

    float relief = 0.2f;
    float panesAcross = 1.f;
    float panesUp = 1.f;

    float uprightBar = 0.026f;
    float levelBar = 0.033f;
    float extraBarAt = 0.f;
    float extraBar = 0.f;
    float divider = 0.f;
    float gap = 0.032f;

    float storey = 3.5f;

    // Metres.
    float archRise = 0.f;
};

// Of windows on the ground and in the top storey.
float curveOfType(int type)
{
    constexpr auto curves =
        std::array {.44f, 0.f, .44f, .75f, .44f, 0.f, 0.f, 0.f, .96f, 0.f};
    return curves.at((std::size_t) type);
}

// The seeds are 3 more than a multiple of 7, to leave the bay widths as they are.
const auto referenceWindows = std::array {
    ReferenceWindow {0, 3, 3.38f, .777f, .185f, .86f, .187f, 4.f, 4.f},
    ReferenceWindow {1, 3, 2.34f, .495f, .196f, .847f, .2f, 1.f, 2.f},
    ReferenceWindow {3, 3, 2.66f, .746f, .147f, .875f, .187f, 2.f, 3.f},
    ReferenceWindow {4, 10, 2.18f, .57f, .19f, .83f, .2f, 3.f, 3.f, .022f, .03f},
    ReferenceWindow {
        4, 24, 2.18f, .57f, .19f, .83f, .2f, 1.f, 1.f, .022f, .03f, .733f, .04f},
    ReferenceWindow {
        5, 3, 2.68f, .637f, .224f, .822f, .2f, 2.f, 2.f, .026f, .033f, .71f, .039f},
    ReferenceWindow {5,
                     10,
                     2.68f,
                     .637f,
                     .224f,
                     .822f,
                     .2f,
                     1.f,
                     2.f,
                     .026f,
                     .033f,
                     0.f,
                     0.f,
                     .031f},
    ReferenceWindow {6, 10, 1.78f, .78f, .23f, .84f, .2f, 1.f, 1.f, .038f, .048f},
    ReferenceWindow {6, 3, 1.78f, .956f, .23f, .84f, .1f, 1.f, 1.f, .038f, .048f},
    ReferenceWindow {7,
                     3,
                     1.55f,
                     .94f,
                     .075f,
                     .925f,
                     .034f,
                     1.f,
                     1.f,
                     .015f,
                     .023f,
                     .24f,
                     .018f,
                     0.f,
                     .011f},
    ReferenceWindow {
        8, 3, 3.37f, .51f, .173f, .84f, .36f, 3.f, 2.f, .026f, .033f, .766f, .047f},
    ReferenceWindow {9, 3, 3.7f, .65f, .39f, .78f}};

constexpr auto baysOfReference = 40;
constexpr auto storeysOfReference = 40;

FacadeView viewOfReference(int samples, const ReferenceWindow& window)
{
    const auto wall = streetWall(window.bay * baysOfReference,
                                 window.storey * storeysOfReference,
                                 storeysOfReference + 1);

    return {
        samples, meshOf(wall, window.type, 0.f, window.seed), WallColours::windows};
}

// Compares every pixel with the average of many points inside it. `pointAt` turns
// image coordinates from -1 to 1 into metres on the wall, and `slopeAt` gives the
// eye's direction there.
template <typename Reference, typename PointAt, typename SlopeAt>
void checkAgainstReference(const Image& image,
                           const AlbedoScale& scale,
                           const Reference& window,
                           const PointAt& pointAt,
                           const SlopeAt& slopeAt)
{
    constexpr auto pointsAcross = 16;
    constexpr auto exactTolerance = 0.045f;

    // The shader takes the edge of an arch to be straight within a pixel, and what
    // is behind it to be the same all over the pixel.
    constexpr auto toleranceOnArches = 0.2f;
    constexpr auto mostPixelsOnArches = imageSize * imageSize / 30;

    const auto tolerance = window.hasArches() ? toleranceOnArches : exactTolerance;
    auto numInexact = 0;
    auto worst = 0.f;

    forEachPixel(
        [&](int x, int y)
        {
            auto inImage = [](float pixelX, float pixelY)
            {
                constexpr auto half = (float) middle;
                return Vec2 {pixelX / half - 1.f, 1.f - pixelY / half};
            };

            const auto slope =
                slopeAt(pointAt(inImage((float) x + 0.5f, (float) y + 0.5f)));
            auto sum = 0.f;

            for (auto row = 0; row < pointsAcross; ++row)
                for (auto column = 0; column < pointsAcross; ++column)
                {
                    auto within = [](int index)
                    { return ((float) index + 0.5f) / (float) pointsAcross; };

                    const auto point = pointAt(inImage((float) x + within(column),
                                                       (float) y + within(row)));
                    sum += window.albedoAt(point.x, point.y, slope);
                }

            const auto expected = sum / (float) (pointsAcross * pointsAcross);
            const auto error = std::abs(scale.shareOf(image.at(x, y)) - expected);
            numInexact += error >= exactTolerance ? 1 : 0;
            worst = std::max(worst, error);
        });

    if (worst >= tolerance || numInexact > mostPixelsOnArches)
        std::printf("type %d, seed %u: %d pixels off by up to %.3f\n",
                    window.type,
                    window.seed,
                    numInexact,
                    (double) worst);

    check(worst < tolerance);
    check(numInexact <= mostPixelsOnArches);
}

// Shows this rectangle of the wall from the front and from both sides, from above
// and from below.
template <typename Reference>
void checkFromAnyAngle(FacadeView& facades,
                       const AlbedoScale& scale,
                       const Reference& reference,
                       const Vec2& centre,
                       const Vec2& halfSize)
{
    auto checkFrom = [&](float sideways, float upTheWall)
    {
        const auto stretch =
            Vec2 {std::hypot(1.f, sideways), std::hypot(1.f, upTheWall)};
        const auto image = facades.imageThrough(
            viewOf({centre.x, centre.y, 0.f},
                   normalize(Vec3 {-sideways, -upTheWall, -1.f}),
                   2.f * halfSize.x / stretch.x,
                   2.f * halfSize.y / stretch.y));

        checkAgainstReference(
            image,
            scale,
            reference,
            [&](const Vec2& at)
            {
                return Vec2 {centre.x + at.x * halfSize.x,
                             centre.y + at.y * halfSize.y};
            },
            [&](const Vec2&) { return Vec2 {sideways, upTheWall}; });
    };

    checkFrom(0.f, 0.f);
    checkFrom(0.7f, 0.f);
    checkFrom(-1.6f, 0.f);
    checkFrom(0.f, 0.8f);
    checkFrom(0.f, -1.3f);
}

// A ground storey as Docs/Port describes it, and the storeys above it.
struct ReferenceGround
{
    ReferenceGround(const ReferenceWindow& upperToUse, int numBaysToUse)
        : type(upperToUse.type)
        , seed(upperToUse.seed)
        , numBays(numBaysToUse)
        , upper(upperToUse)
        , entrance(frontWith(0.025f, 2.f))
        , usual(entrance)
    {
        if (type == tenement || type == rowHouse || type == apartmentBlock)
            usual = home();
        else if (type != church)
            usual = frontWith(0.205f, 1.f);
    }

    ReferenceWindow frontWith(float sillInMetres, float panesAcross) const
    {
        auto front = upper;
        front.storey = height;
        front.width = 0.811f;
        front.sill = sillInMetres / height;
        front.head = 0.793f;
        front.relief = 0.27f;
        front.panesAcross = panesAcross;
        front.panesUp = 1.f;
        front.extraBarAt = 0.766f;
        front.extraBar = 0.047f;
        front.divider = 0.f;
        front.archRise = front.riseOf(curveOfType(type));
        return front;
    }

    ReferenceWindow home() const
    {
        auto window = frontWith(0.f, type == apartmentBlock ? 2.f : 1.f);
        window.width = 0.52f;
        window.sill = 0.245f;
        window.head = 0.795f;
        window.relief = 0.24f;
        window.extraBar = 0.f;
        window.archRise = window.riseOf(curveOfType(type));
        return window;
    }

    float albedoAt(float along, float up, const Vec2& slope) const
    {
        return albedoOf(windowPartColour(partAt(along, up, slope)));
    }

    bool hasArches() const { return entrance.hasArches(); }
    int entranceColumn() const { return (int) seed % numBays; }

    WindowPart partAt(float along, float up, const Vec2& slope) const
    {
        if (up >= height)
            return upper.partAt(along, up - height, slope);

        const auto column = (int) std::floor(along / upper.bay);
        return (column == entranceColumn() ? entrance : usual)
            .partAt(along, up, slope);
    }

    WallRecord wall(int upperStoreys) const
    {
        return streetWall(upper.bay * (float) numBays,
                          height + upper.storey * (float) upperStoreys,
                          upperStoreys + 1,
                          height);
    }

    static constexpr auto apartmentBlock = 5;
    static constexpr auto church = 8;
    static constexpr auto height = 4.5f;

    int type = 0;
    unsigned seed = plainSeed;
    int numBays = 1;

    ReferenceWindow upper;
    ReferenceWindow entrance;
    ReferenceWindow usual;
};

FacadeView viewOfGround(int samples, const ReferenceGround& ground, int upperStoreys)
{
    return {samples,
            meshOf(ground.wall(upperStoreys), ground.type, 0.f, ground.seed),
            WallColours::windows};
}

// The average of a whole bay on either side of the wall's middle.
template <typename Reference>
float averageOf(const Reference& reference, const ReferenceWindow& window)
{
    constexpr auto points = 512;
    auto sum = 0.f;

    for (auto row = 0; row < points; ++row)
        for (auto column = 0; column < points; ++column)
        {
            const auto along = ((float) column + 0.5f) / points * 2.f * window.bay;
            const auto up = ((float) row + 0.5f) / points * window.storey;
            sum += reference.albedoAt(along, up, {});
        }

    return sum / (float) (points * points);
}

float averageOf(const ReferenceWindow& window)
{
    return averageOf(window, window);
}

// The trim around the windows of one storey, painted point by point in the order
// that Docs/Port gives. Lengths are in metres.
struct ReferenceTrim
{
    float albedoAt(float along, float up, const Vec2& slope) const
    {
        const auto x = along - (std::floor(along / window.bay) + 0.5f) * window.bay;
        const auto y = up - std::floor(up / window.storey) * window.storey;
        const auto isWindow = window.partAt(along, up, slope) != WindowPart::wall;
        const auto albedo =
            isWindow ? albedoOf(trimPartColour(TrimPart::window)) : paintedAt(x, y);

        return hasCornice ? withCornice(albedo, window.storey - y) : albedo;
    }

    float withCornice(float albedo, float fromTop) const
    {
        const auto height = std::clamp(0.105f * window.storey, 0.16f, 0.53f);
        const auto shadow = std::clamp(slopeToSun() * 0.31f, 0.16f, 0.92f);

        if (fromTop > height + shadow)
            return albedo;

        if (fromTop > height)
            return albedo * (1.f - (0.16f + 0.43f * towardsSun().z));

        const auto trim = albedoOf(trimPartColour(TrimPart::trim));

        if (fromTop > height - 0.076f)
            return trim * 0.66f * 0.65f;

        return trim * (fromTop < 0.244f ? 1.15f : 0.66f);
    }

    static Vec3 towardsSun() { return lightAt({}, 0.f).towardsSun; }

    // Up the south wall, for each metre in front of it.
    static float slopeToSun()
    {
        const auto sun = towardsSun();
        return sun.y / std::max(sun.z, 0.26f);
    }

    // `x` and `y` are from the middle of the bay and the foot of the storey.
    float paintedAt(float x, float y) const
    {
        const auto fromMiddle = std::abs(x);
        const auto trim = albedoOf(trimPartColour(TrimPart::trim));
        const auto halfBay = window.bay * 0.5f;
        const auto halfWidth = window.width * halfBay;
        const auto sill = window.sill * window.storey;
        const auto head = window.head * window.storey;

        // Unlike in the original, nothing in a bay overlaps its piers.
        const auto betweenPiers = std::max(halfBay - pierWidth, halfWidth);
        auto paint = albedoOf(trimPartColour(TrimPart::backing));

        auto cover = [&](float brightness, float strength)
        { paint = std::lerp(paint, trim * brightness, strength); };

        if (hasMetal && fromMiddle < halfWidth)
            paint =
                std::lerp(paint, albedoOf(trimPartColour(TrimPart::metal)), 0.81f);

        if (order > 0.f)
        {
            if (fromMiddle > betweenPiers)
                cover(1.f, order);
            else if (y < 0.224f)
                cover(1.154f, order);
        }

        if (surround == 0.f || fromMiddle > betweenPiers)
            return paint;

        const auto halfSurround = halfWidth + surroundWidth;

        // Unlike in the original, square around an arch too.
        if (fromMiddle < halfSurround && y > sill && y < head + surroundWidth)
            cover(0.92f, surround);

        const auto isArched = window.archRise > 0.f;
        const auto isUnderHead = fromMiddle < halfWidth + 0.13f;

        if (!isArched && isUnderHead && y > head && y < head + 0.205f)
            cover(1.02f, surround > 0.5f ? 0.91f : 0.32f);

        if (fromMiddle < 0.11f && y > head && y < head + 0.262f)
        {
            if (isArched)
                cover(1.185f, 1.f);
            else if (hasKeystone)
                cover(1.13f, 0.86f);
        }

        if (isUnderHead && y > sill - 0.118f && y < sill)
            cover(1.13f, 1.f);

        return paint;
    }

    bool hasArches() const { return window.hasArches(); }

    // With the head that windows on the ground and in the top storey have.
    ReferenceTrim arched() const
    {
        auto trim = *this;
        trim.window.archRise = window.riseOf(curveOfType(type));
        return trim;
    }

    ReferenceTrim ofTopStorey() const
    {
        auto trim = arched();
        trim.hasCornice = surround > 0.f;
        return trim;
    }

    ReferenceTrim onGround(const ReferenceWindow& groundWindow) const
    {
        auto trim = *this;
        trim.window = groundWindow;
        trim.surroundWidth = 0.16f;
        trim.pierWidth = 0.f;
        trim.order = 0.f;
        trim.hasMetal = false;
        return trim;
    }

    int type = 0;
    unsigned seed = plainSeed;
    ReferenceWindow window;

    float order = 0.f;
    float pierWidth = 0.127f;
    float surround = 0.f;
    float surroundWidth = 0.072f;
    bool hasKeystone = false;
    bool hasMetal = false;
    bool hasCornice = false;
};

ReferenceTrim trimOf(const ReferenceWindow& window)
{
    constexpr auto orders =
        std::array {.43f, .15f, .15f, 1.f, .86f, .15f, .57f, 0.f, .88f, 0.f};
    constexpr auto surrounds =
        std::array {.8f, .61f, .8f, .8f, .35f, .35f, .35f, 0.f, .8f, 0.f};

    const auto type = window.type;
    const auto index = (std::size_t) type;
    const auto isRibbon = type == 6 && window.seed % 3 == 0;
    const auto isLoft = type == 0 || type == 3;

    auto trim = ReferenceTrim {type, window.seed, window};
    trim.order = orders.at(index);
    trim.pierWidth = type == oldOffice ? 0.25f : isLoft ? 0.155f : 0.127f;
    trim.surround = isRibbon ? 0.f : surrounds.at(index);
    trim.surroundWidth =
        type == tenement || type == rowHouse || type == 8 ? 0.115f : 0.072f;
    trim.hasKeystone = type == tenement || type == rowHouse || type == oldOffice;
    trim.hasMetal = type == oldOffice && window.seed % 5 <= 2;

    if (window.seed % 5 == 1)
        return trim.arched();

    return trim;
}

// Those of every other test, a row house, and an office with arches all the way up.
template <typename Visit>
void forEachTrim(const Visit& visit)
{
    for (const auto& window: referenceWindows)
        visit(trimOf(window));

    visit(trimOf({2, 3, 2.12f, .526f, .172f, .864f}));
    visit(trimOf({4, 31, 2.18f, .57f, .19f, .83f}));
}

auto tTrim = test("Facade/trimMatchesTheReferenceInEveryKindOfStorey") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto upperStoreys = 3;
        constexpr auto numBays = 9;
        const auto scale = AlbedoScale {view};

        forEachTrim(
            [&](const ReferenceTrim& trim)
            {
                const auto& window = trim.window;
                const auto ground = ReferenceGround {window, numBays};
                auto facades = FacadeView {
                    view.scene.sampleCount(),
                    meshOf(ground.wall(upperStoreys), trim.type, 0.f, trim.seed),
                    WallColours::trim};

                auto checkBay =
                    [&](const ReferenceTrim& reference, int column, float foot)
                {
                    const auto middleOfBay = ((float) column + 0.5f) * window.bay;
                    const auto height = reference.window.storey;
                    const auto image = facades.imageOf(
                        middleOfBay, foot + height * 0.5f, window.bay, height);

                    checkAgainstReference(
                        image,
                        scale,
                        reference,
                        [&](const Vec2& at)
                        {
                            return Vec2 {middleOfBay + at.x * 0.5f * window.bay,
                                         (at.y + 1.f) * 0.5f * height};
                        },
                        [](const Vec2&) { return Vec2 {}; });
                };

                const auto entrance = ground.entranceColumn();
                const auto topFoot = ReferenceGround::height
                                     + window.storey * (float) (upperStoreys - 1);

                checkBay(trim, entrance, ReferenceGround::height);
                checkBay(trim.ofTopStorey(), entrance, topFoot);
                checkBay(trim.onGround(ground.entrance), entrance, 0.f);
                checkBay(trim.onGround(ground.usual), entrance + 1, 0.f);
            });
    });

auto tStableTrim = test("Facade/trimAveragesTheSameNearAndFar") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto numBays = 160;
        const auto scale = AlbedoScale {view};

        forEachTrim(
            [&](const ReferenceTrim& trim)
            {
                const auto& window = trim.window;
                const auto wall = streetWall(
                    window.bay * numBays, window.storey * numBays, numBays + 1);
                auto facades = FacadeView {view.scene.sampleCount(),
                                           meshOf(wall, trim.type, 0.f, trim.seed),
                                           WallColours::trim};
                const auto expected = averageOf(trim, window);

                for (auto baysInView: {2, 8, 24, 38, 54, 70, 96, 130})
                {
                    const auto image =
                        facades.imageOf(wall.width * 0.5f,
                                        wall.rise * 0.5f,
                                        window.bay * (float) baysInView,
                                        window.storey * (float) baysInView);
                    const auto [mean, spread] = brightnessOf(image, scale);

                    check(std::abs(mean - expected) < 0.02f);

                    if (baysInView > imageSize)
                        check(spread < 0.04f);
                }
            });
    });

auto tWholeBays = test("Facade/aWallHasWholeBaysAtBothEnds") = onGpu(
    [](OffscreenView& view)
    {
        const auto samples = view.scene.sampleCount();

        checkBays(samples, streetWall(11.3f, 3.f, 2), 5);
        checkBays(samples, streetWall(10.f, 3.f, 2), 5);
        checkBays(samples, streetWall(3.f, 3.f, 2), 1);
    });

auto tOpenSideBays = test("Facade/anOpenSideHasWiderBaysThanAStreetFront") = onGpu(
    [](OffscreenView& view)
    {
        auto wall = streetWall(19.08f, 3.f, 2);
        checkBays(view.scene.sampleCount(), wall, 9);

        wall.frontage = openSide;
        checkBays(view.scene.sampleCount(), wall, 8);
    });

auto tStoreysMeet = test("Facade/storeysMeetWhereWallsOfASlopeMeet") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto width = 7.02f;
        constexpr auto top = 16.f;

        auto uphill = streetWall(width, top - 1.5f, 5, 2.5f);
        uphill.floorY = 1.5f;

        auto mesh = WallMesh {};
        mesh.buildings.add(buildingOf(tenement));
        addWall(mesh, streetWall(width, top, 5, 4.f), {-width, 0.f, 0.f}, south);
        addWall(mesh, uphill, {}, east);

        const auto diagonal = normalize(Vec3 {-1.f, 0.f, -1.f});
        const auto viewWidth = width * std::numbers::sqrt2_v<float>;
        auto facades =
            FacadeView {view.scene.sampleCount(), mesh, WallColours::windows};
        const auto image = facades.imageThrough(
            viewOf({0.f, 10.f, 0.f}, diagonal, viewWidth, top - 4.f));

        // The middle of the bay on each side of the corner.
        constexpr auto fromCorner = imageSize / 12;
        const auto left = middle - 1 - fromCorner;
        const auto right = middle + fromCorner;
        auto openRows = 0;

        for (auto y = 0; y < imageSize; ++y)
        {
            const auto isOpen =
                isOpening(image.at(left, y), image.at(middle - 1, 0));
            check(isOpen == isOpening(image.at(right, y), image.at(middle, 0)));
            openRows += isOpen ? 1 : 0;
        }

        constexpr auto openShare = 0.847f - 0.196f;
        check(std::abs((float) openRows - openShare * (float) imageSize) <= 4.f);
    });

auto tBlankWalls = test("Facade/partyWallsAndSliversArePlain") = onGpu(
    [](OffscreenView& view)
    {
        const auto samples = view.scene.sampleCount();

        auto plainIn = [&](const WallRecord& wall, int type)
        {
            auto facades = FacadeView {samples, meshOf(wall, type)};
            return isPlain(facades.imageOf(
                wall.width * 0.5f, wall.rise * 0.5f, wall.width, wall.rise));
        };

        for (auto type: {tenement, glassTower})
        {
            auto wall = streetWall(12.f, 14.f, 4, 4.f);
            check(!plainIn(wall, type));

            wall.frontage = partyWall;
            check(plainIn(wall, type));
            check(plainIn(streetWall(1.05f, 14.f, 4, 4.f), type));
        }
    });

auto tFoundation = test("Facade/aWallIsFoundationBelowItsGroundStorey") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto buried = 2.f;
        auto wall = streetWall(12.f, 14.f, 4, 4.f);
        auto facades =
            FacadeView {view.scene.sampleCount(), meshOf(wall, tenement, buried)};

        const auto below = facades.imageOf(6.f, -1.f, 12.f, 1.8f);
        // The entrance, which reaches lower, is in the fourth bay.
        const auto justAbove = facades.imageOf(3.f, 0.3f, 6.f, 0.5f);

        check(isPlain(below));
        check(isPlain(justAbove));
        check(below.at(middle, middle).g < justAbove.at(middle, middle).g);
    });

auto tRaisedWall = test("Facade/aRaisedWallIsPlainAroundItsFoot") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto buried = 0.05f;
        auto wall = streetWall(12.f, 14.f, 4);
        auto facades = FacadeView {view.scene.sampleCount(),
                                   meshOf(wall, tenement, buried),
                                   WallColours::windows};

        check(isPlain(facades.imageOf(6.f, 0.f, 12.f, 0.09f)));
    });

auto tStableBrightness = test("Facade/theAverageIsTheSameNearAndFar") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto numBays = 160;
        const auto scale = AlbedoScale {view};

        for (const auto& window: referenceWindows)
        {
            const auto wall = streetWall(
                window.bay * numBays, window.storey * numBays, numBays + 1);
            auto facades = FacadeView {view.scene.sampleCount(),
                                       meshOf(wall, window.type, 0.f, window.seed),
                                       WallColours::windows};
            const auto expected = averageOf(window);

            for (auto baysInView: {2, 8, 24, 38, 54, 70, 96, 130})
            {
                const auto image =
                    facades.imageOf(wall.width * 0.5f,
                                    wall.rise * 0.5f,
                                    window.bay * (float) baysInView,
                                    window.storey * (float) baysInView);
                const auto [mean, spread] = brightnessOf(image, scale);

                check(std::abs(mean - expected) < 0.02f);

                if (baysInView > imageSize)
                    check(spread < 0.04f);
            }
        }
    });

auto tNoSeams = test("Facade/noWindowsShowWhereAnUpperSectionStarts") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto width = 23.4f;
        constexpr auto rise = 14.f;

        auto upper = streetWall(width, rise, 5);
        upper.floorY = rise;

        auto mesh = WallMesh {};
        mesh.buildings.add(buildingOf(tenement));
        addWall(mesh, streetWall(width, rise, 4, 3.5f), {}, south);
        addWall(mesh, upper, {}, south);
        auto facades =
            FacadeView {view.scene.sampleCount(), mesh, WallColours::windows};

        for (auto pixelsUp: {0.1f, 0.3f, 0.5f, 0.7f, 0.9f})
        {
            constexpr auto height = 0.8f;
            const auto centreUp = rise + pixelsUp * height / (float) imageSize;
            check(isPlain(facades.imageOf(width * 0.5f, centreUp, 8.f, height)));
        }
    });

auto tWindowsFromTheSide =
    test("Facade/recessesFramesAndPanesMatchTheReferenceFromAnyAngle") = onGpu(
        [](OffscreenView& view)
        {
            const auto scale = AlbedoScale {view};

            for (const auto& window: referenceWindows)
            {
                auto facades = viewOfReference(view.scene.sampleCount(), window);
                checkFromAnyAngle(facades,
                                  scale,
                                  window,
                                  {window.bay * 20.f, window.storey * 20.5f},
                                  {window.bay, window.storey * 0.5f});
            }
        });

auto tGroundStorey =
    test("Facade/shopsHomesAndEntrancesMatchTheReferenceFromAnyAngle") = onGpu(
        [](OffscreenView& view)
        {
            const auto scale = AlbedoScale {view};

            for (const auto& window: referenceWindows)
            {
                const auto ground = ReferenceGround {window, 9};
                auto facades = viewOfGround(view.scene.sampleCount(), ground, 3);
                const auto shownHeight = ReferenceGround::height + 1.f;
                const auto entranceMiddle =
                    ((float) ground.entranceColumn() + 0.5f) * window.bay;

                checkFromAnyAngle(facades,
                                  scale,
                                  ground,
                                  {entranceMiddle, shownHeight * 0.5f},
                                  {window.bay * 1.4f, shownHeight * 0.5f});
            }
        });

auto tStableGround = test("Facade/aGroundStoreyAveragesTheSameNearAndFar") = onGpu(
    [](OffscreenView& view)
    {
        struct Size
        {
            int bays = 0;
            int upperStoreys = 0;
        };

        const auto scale = AlbedoScale {view};

        for (const auto& window: referenceWindows)
        {
            const auto upperAverage = averageOf(window);

            for (auto [bays, upperStoreys]:
                 {Size {8, 1}, Size {40, 2}, Size {60, 20}, Size {160, 60}})
            {
                const auto ground = ReferenceGround {window, bays};
                const auto wall = ground.wall(upperStoreys);
                auto facades =
                    viewOfGround(view.scene.sampleCount(), ground, upperStoreys);
                const auto image = facades.imageOf(
                    wall.width * 0.5f, wall.rise * 0.5f, wall.width, wall.rise);

                const auto usual = averageOf(ground.usual);
                const auto groundAverage =
                    usual + (averageOf(ground.entrance) - usual) / (float) bays;
                const auto groundShare = ReferenceGround::height / wall.rise;

                auto top = window;
                top.archRise = top.riseOf(curveOfType(top.type));
                const auto aboveGround =
                    upperAverage
                    + (averageOf(top) - upperAverage) / (float) upperStoreys;
                const auto expected =
                    aboveGround + (groundAverage - aboveGround) * groundShare;

                check(std::abs(brightnessOf(image, scale).mean - expected) < 0.02f);
            }
        }
    });

auto tOneEntrance = test("Facade/everyWallHasOneEntranceAndCivicOnesHaveMore") =
    onGpu(
        [](OffscreenView& view)
        {
            constexpr auto civicBuilding = 8;
            constexpr auto belowShopWindows = 0.2f;

            for (const auto& window: referenceWindows)
                for (auto bays: {1, 2, 5, 7})
                    for (auto kind: {openSide, street})
                    {
                        auto ground = ReferenceGround {window, bays};
                        auto wall = ground.wall(2);
                        wall.frontage = kind;
                        wall.width *= kind == openSide ? 1.14f : 1.f;

                        auto facades =
                            FacadeView {view.scene.sampleCount(),
                                        meshOf(wall, window.type, 0.f, window.seed),
                                        WallColours::windows};
                        const auto image = facades.imageOf(wall.width * 0.5f,
                                                           belowShopWindows * 0.5f,
                                                           wall.width,
                                                           belowShopWindows);

                        const auto isCivic = window.type == civicBuilding;
                        check(openingsInRow(image, middle) == (isCivic ? bays : 1));

                        const auto entranceMiddle =
                            ((float) ground.entranceColumn() + 0.5f) / (float) bays;
                        const auto x = (int) (entranceMiddle * (float) imageSize);
                        check(isOpening(image.at(x, middle), image.at(0, middle)));
                    }
        });

auto tSlopedGround = test("Facade/slopesCutNoGroundStoreyShort") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto shop = 6;
        constexpr auto top = 24.f;
        constexpr auto width = 21.4f;

        for (auto type: {shop, tenement})
            for (auto firstStorey: {0.75f, 2.6f, 3.4f, 4.7f, 6.15f, 7.5f})
            {
                const auto isBuried = firstStorey < 1.f;
                const auto rise = isBuried ? firstStorey : top + firstStorey;
                auto facades = FacadeView {
                    view.scene.sampleCount(),
                    meshOf(streetWall(width, rise, isBuried ? 1 : 8, firstStorey),
                           type),
                    WallColours::windows};

                // The first bay: the entrance is in the fourth.
                const auto bays = std::round(width / (type == shop ? 1.78f : 2.34f));
                const auto bay = width / bays;
                const auto image = facades.imageOf(
                    bay * 0.5f, firstStorey * 0.5f, bay * 0.1f, firstStorey);

                const auto sill = type == shop ? 0.205f : 0.245f * firstStorey;
                const auto share = type == shop ? 0.793f : 0.795f;
                const auto openShare = share - sill / firstStorey;
                const auto wallColour = image.at(middle, 0);
                auto openRows = 0;
                auto edges = 0;

                for (auto y = 0; y < imageSize; ++y)
                {
                    // A recess counts as well, but the wall does not.
                    const auto isOpen = image.at(middle, y).g < wallColour.g * 0.9f;
                    const auto wasOpen =
                        y > 0 && image.at(middle, y - 1).g < wallColour.g * 0.9f;
                    openRows += isOpen ? 1 : 0;
                    edges += isOpen != wasOpen ? 1 : 0;
                }

                check(edges == 2);
                check(std::abs((float) openRows - openShare * (float) imageSize)
                      <= 2.f);
            }
    });

auto tGroundTrim = test("Facade/groundStoreysOfMasonryAreFramedInTrim") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto utilityBuilding = 9;
        constexpr auto firstStorey = 4.5f;
        const auto darkBrick =
            eacp::GPU::UNorm8x4::fromFloats(0.3f, 0.2f, 0.2f, 1.f);

        // Between the head of the ground storey's openings and its top, against the
        // same place in the storey above.
        auto groundBrightness = [&](int type)
        {
            constexpr auto middleOfTenementBay = 15.f;
            constexpr auto middleOfOfficeBay = 16.07f;
            const auto along =
                type == oldOffice ? middleOfOfficeBay : middleOfTenementBay;

            // So high that the street takes no light from either storey.
            constexpr auto foot = 30.f;
            auto wall = streetWall(30.f, 18.f, 4, firstStorey);
            wall.floorY = foot;
            auto mesh = meshOf(wall, type);
            mesh.buildings[0].colour = darkBrick;
            auto facades = FacadeView {view.scene.sampleCount(), mesh};
            auto brightnessAt = [&](float storey)
            {
                return facades
                    .imageOf(along, foot + firstStorey * (storey + 0.95f), 1.f, 0.1f)
                    .at(middle, middle)
                    .g;
            };

            return brightnessAt(0.f) / brightnessAt(1.f);
        };

        const auto aroundHomes = groundBrightness(tenement);
        const auto aroundShops = groundBrightness(oldOffice);
        check(aroundHomes > 1.1f);
        check(aroundShops > 1.1f);
        check(std::abs(groundBrightness(utilityBuilding) - 1.f) < 0.01f);
        check(std::abs(groundBrightness(glassTower) - 1.f) > 0.01f);
    });

auto tCornices = test("Facade/onlyMasonryWithWindowsHasACornice") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto storeys = 5;
        const auto scale = AlbedoScale {view};
        const auto backing = albedoOf(trimPartColour(TrimPart::backing));

        auto brightnessAtTop = [&](const ReferenceWindow& window, std::uint8_t kind)
        {
            auto wall = streetWall(
                window.bay * 9.f, window.storey * (float) storeys, storeys + 1);
            wall.frontage = kind;
            auto facades = FacadeView {view.scene.sampleCount(),
                                       meshOf(wall, window.type, 0.f, window.seed),
                                       WallColours::trim};
            return brightnessOf(
                       facades.imageOf(
                           window.bay * 4.5f, wall.rise - 0.03f, 0.2f, 0.04f),
                       scale)
                .mean;
        };

        for (const auto& window: referenceWindows)
        {
            const auto isDressed = trimOf(window).surround > 0.f;
            const auto atTop = brightnessAtTop(window, street);

            check(isDressed ? atTop > 2.f * backing
                            : std::abs(atTop - backing) < 0.02f);
            check(std::abs(brightnessAtTop(window, partyWall) - backing) < 0.02f);
        }
    });

auto tSkyAccess = test("Facade/streetFrontsAreDarkerAtTheirFoot") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto garage = 9;
        const auto scale = AlbedoScale {view};

        // At a wall's end, away from the windows.
        auto brightnessAt = [&](std::uint8_t kind, float up)
        {
            auto wall = streetWall(37.f, 60.f, 16, 4.f);
            wall.frontage = kind;
            auto facades =
                FacadeView {view.scene.sampleCount(), meshOf(wall, garage)};
            return brightnessOf(facades.imageOf(0.1f, up, 0.1f, 0.1f), scale).mean;
        };

        const auto open = brightnessAt(street, 30.f);
        check(std::abs(brightnessAt(street, 17.f) - open) < 0.02f);
        check(std::abs(brightnessAt(street, 0.2f) - 0.76f * open) < 0.02f);
        check(std::abs(brightnessAt(partyWall, 0.2f) - brightnessAt(partyWall, 30.f))
              < 0.01f);
    });

auto tWindowsInPerspective = test("Facade/theEyesPlaceSetsWhichSideOfARecessShows") =
    onGpu(
        [](OffscreenView& view)
        {
            const auto scale = AlbedoScale {view};
            const auto& window = referenceWindows[10];
            auto facades = viewOfReference(view.scene.sampleCount(), window);

            // Close, so that the fog is too thin to matter.
            constexpr auto fromWall = 2.f;
            const auto eye =
                Vec3 {window.bay * 20.2f, window.storey * 20.6f, fromWall};
            const auto image =
                facades.imageThrough(Mat4::perspectiveReversedZ(
                                         1.f, std::numbers::pi_v<float> / 2.f, 0.09f)
                                     * Mat4::lookAt(eye, eye + north, upwards));

            checkAgainstReference(
                image,
                scale,
                window,
                [&](const Vec2& at)
                { return Vec2 {eye.x + at.x * fromWall, eye.y + at.y * fromWall}; },
                [&](const Vec2& at)
                {
                    return Vec2 {(eye.x - at.x) / fromWall,
                                 (eye.y - at.y) / fromWall};
                });
        });

auto tGlassWithoutLight = test("Facade/glassReflectsTheSkyWithoutLightOnTheWall") =
    onGpu(
        [](OffscreenView& view)
        {
            const auto wall = streetWall(31.f, 35.f, 11);

            auto imageOf = [&](int type)
            {
                auto facades =
                    FacadeView {view.scene.sampleCount(), meshOf(wall, type)};
                facades.walls.setLight(clearDarkness());
                return facades.imageOf(15.5f, 17.5f, 3.f, 3.5f);
            };

            auto shareLit = [](const Image& image)
            {
                auto lit = 0;
                forEachPixel(
                    [&](int x, int y)
                    {
                        const auto pixel = image.at(x, y);
                        lit += pixel.b > 0.2f && pixel.b > pixel.r ? 1 : 0;
                    });
                return (float) lit / (float) (imageSize * imageSize);
            };

            check(shareLit(imageOf(glassTower)) > 0.75f);
            check(shareLit(imageOf(tenement)) > 0.2f);
            check(shareLit(imageOf(tenement)) < 0.35f);
        });

auto tGrazingGlass = test("Facade/glassIsBrighterAtAGrazingAngle") = onGpu(
    [](OffscreenView& view)
    {
        static constexpr auto middleOfPane = Vec3 {15.5f, 17.5f, 0.f};
        const auto wall = streetWall(31.f, 35.f, 11);
        auto facades =
            FacadeView {view.scene.sampleCount(), meshOf(wall, glassTower)};
        facades.walls.setLight(clearDarkness());

        auto brightnessFrom = [&](const Vec3& direction)
        {
            const auto image =
                facades.imageThrough(viewOf(middleOfPane, direction, 1.5f, 3.5f));
            auto brightest = 0.f;
            forEachPixel([&](int x, int y)
                         { brightest = std::max(brightest, image.at(x, y).g); });
            return brightest;
        };

        check(brightnessFrom(normalize(Vec3 {-6.f, 0.f, -1.f}))
              > 1.15f * brightnessFrom(north));
    });

auto tStableGlass = test("Facade/aGlassTowerIsAsBrightNearAndFar") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto bay = 1.55f;
        constexpr auto storey = 3.5f;
        constexpr auto numBays = 160;

        const auto scale = AlbedoScale {view};
        const auto wall = streetWall(bay * numBays, storey * numBays, numBays + 1);
        auto facades =
            FacadeView {view.scene.sampleCount(), meshOf(wall, glassTower)};

        auto brightnessWith = [&](int baysInView)
        {
            return brightnessOf(facades.imageOf(wall.width * 0.5f,
                                                wall.rise * 0.5f,
                                                bay * (float) baysInView,
                                                storey * (float) baysInView),
                                scale);
        };

        const auto near = brightnessWith(24).mean;

        for (auto baysInView: {48, 70, 96, 130})
            check(std::abs(brightnessWith(baysInView).mean - near) < 0.015f);

        check(brightnessWith(130).spread < 0.04f);
    });

// Walls side by side, each with one strip of windows at its middle, as Docs/Port
// describes them. Worked out at single points, in metres.
struct ReferenceStrip
{
    float albedoAt(float along, float up, const Vec2&) const
    {
        return albedoOf(windowPartColour(partAt(along, up)));
    }

    static bool hasArches() { return false; }

    float width() const
    {
        return std::min(1.73f * (float) windows, 0.68f * wallWidth);
    }

    WindowPart partAt(float along, float up) const
    {
        constexpr auto halfBar = 0.054f;

        const auto window = width() / (float) windows;
        const auto x = along - std::floor(along / wallWidth) * wallWidth
                       - (wallWidth - width()) * 0.5f;
        const auto share = up / storey - std::floor(up / storey);

        if (x < -halfBar || x > width() + halfBar)
            return WindowPart::wall;

        const auto intoWindow = x - std::floor(x / window) * window;
        const auto fromBar = std::min(intoWindow, window - intoWindow);

        if (fromBar < halfBar)
            return WindowPart::frame;

        return partOfWindow(share, fromBar / window);
    }

    WindowPart partOfWindow(float up, float fromSide) const
    {
        const auto isEmpireState = style == StripStyle::redFrames;
        const auto foot = isEmpireState ? 0.f : 0.203f;
        const auto head = isEmpireState ? 0.65f : 0.828f;

        if (up < foot || up > head)
            return WindowPart::wall;

        const auto isGlass = isEmpireState ? up > 0.04f && up < 0.6f
                                                 && std::abs(up - 0.316f) > 0.0135f
                                                 && fromSide > 0.09f
                                           : up > 0.234f && up < 0.792f
                                                 && std::abs(up - 0.5165f) > 0.0155f
                                                 && fromSide > 0.07f;

        return isGlass ? WindowPart::glass : WindowPart::frame;
    }

    WallRecord wall(int storeys) const
    {
        auto record = streetWall(wallWidth, storey * (float) storeys, storeys + 1);
        record.elevation = (std::uint32_t) windows;
        return record;
    }

    WallMesh row(int numWalls, int storeys) const
    {
        auto mesh = WallMesh {};
        mesh.buildings.add(buildingOf(type, seed));
        mesh.buildings[0].strips = style;

        for (auto index = 0; index < numWalls; ++index)
            addWall(mesh, wall(storeys), east * (wallWidth * (float) index), south);

        return mesh;
    }

    int windows = 1;
    float wallWidth = 1.f;
    StripStyle style = StripStyle::redFrames;

    int type = oldOffice;
    unsigned seed = plainSeed;
    float storey = 3.72f;
};

// The fourth one is so narrow that its windows are too.
const auto referenceStrips =
    std::array {ReferenceStrip {1, 3.6f},
                ReferenceStrip {2, 5.1f},
                ReferenceStrip {3, 6.7f},
                ReferenceStrip {2, 4.f},
                ReferenceStrip {2, 4.7f, StripStyle::ribbedSpandrels},
                ReferenceStrip {1, 2.23f, StripStyle::darkSpandrels}};

auto tStrips = test("Facade/stripsOfWindowsMatchTheReferenceFromAnyAngle") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto storeys = 5;
        const auto scale = AlbedoScale {view};

        for (const auto& strip: referenceStrips)
        {
            auto facades = FacadeView {view.scene.sampleCount(),
                                       strip.row(3, storeys),
                                       WallColours::windows};

            checkFromAnyAngle(facades,
                              scale,
                              strip,
                              {strip.wallWidth * 1.5f, strip.storey * 2.5f},
                              {strip.wallWidth * 0.5f, strip.storey * 0.7f});
        }
    });

auto tStableStrips = test("Facade/stripsAverageTheSameNearAndFar") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto numWalls = 160;
        const auto scale = AlbedoScale {view};

        for (const auto& strip: referenceStrips)
        {
            auto facades = FacadeView {view.scene.sampleCount(),
                                       strip.row(numWalls, numWalls),
                                       WallColours::windows};

            constexpr auto points = 512;
            auto expected = 0.f;

            for (auto row = 0; row < points; ++row)
                for (auto column = 0; column < points; ++column)
                {
                    auto within = [](int index)
                    { return ((float) index + 0.5f) / (float) points; };

                    expected += strip.albedoAt(within(column) * strip.wallWidth,
                                               within(row) * strip.storey,
                                               {});
                }

            expected /= (float) (points * points);

            for (auto wallsInView: {2, 8, 24, 38, 54, 70, 96, 130})
            {
                const auto shown = (float) wallsInView;
                const auto image = facades.imageOf(strip.wallWidth * numWalls * 0.5f,
                                                   strip.storey * numWalls * 0.5f,
                                                   strip.wallWidth * shown,
                                                   strip.storey * shown);
                const auto [mean, spread] = brightnessOf(image, scale);

                check(std::abs(mean - expected) < 0.02f);

                if (wallsInView > imageSize)
                    check(spread < 0.04f);
            }
        }
    });

auto tStripAboveGround = test("Facade/aStripStartsAboveTheGroundStorey") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto groundStorey = 5.f;
        auto wall = streetWall(6.f, 20.f, 5, groundStorey);

        auto imageOfGround = [&](int windows)
        {
            wall.elevation = (std::uint32_t) windows;
            auto facades =
                FacadeView {view.scene.sampleCount(), meshOf(wall, oldOffice)};
            return facades.imageOf(3.f, groundStorey * 0.45f, 6.f, 4.f);
        };

        const auto without = imageOfGround(0);
        const auto with = imageOfGround(2);

        check(!isPlain(with));
        forEachPixel([&](int x, int y)
                     { check(isSame(with.at(x, y), without.at(x, y))); });
    });

auto tStripColours = test("Facade/stripsHaveTheColoursOfTheirLandmark") = onGpu(
    [](OffscreenView& view)
    {
        struct Seen
        {
            int numRed = 0;
            Color spandrel;
        };

        auto look = [&](StripStyle style)
        {
            constexpr auto storeys = 3;
            constexpr auto middleOfSpandrel = 0.9f;

            const auto strip = ReferenceStrip {2, 4.7f, style};
            auto facades =
                FacadeView {view.scene.sampleCount(), strip.row(1, storeys)};

            const auto windows = facades.imageOf(strip.wallWidth * 0.5f,
                                                 strip.storey * 1.5f,
                                                 strip.width(),
                                                 strip.storey);
            const auto oneWindow = strip.width() * 0.5f;
            const auto spandrel =
                facades.imageOf((strip.wallWidth - oneWindow) * 0.5f,
                                strip.storey * (1.f + middleOfSpandrel),
                                oneWindow * 0.2f,
                                strip.storey * 0.02f);

            auto seen = Seen {.spandrel = spandrel.at(middle, middle)};

            forEachPixel(
                [&](int x, int y)
                {
                    const auto pixel = windows.at(x, y);
                    seen.numRed += pixel.r > pixel.g * 1.4f ? 1 : 0;
                });

            return seen;
        };

        const auto empireState = look(StripStyle::redFrames);
        const auto shaft = look(StripStyle::ribbedSpandrels);
        const auto setback = look(StripStyle::darkSpandrels);
        const auto podium = look(StripStyle::marbleSpandrels);

        check(empireState.numRed > imageSize);
        check(shaft.numRed == 0);
        check(setback.numRed == 0);
        check(podium.numRed == 0);

        check(empireState.spandrel.g < setback.spandrel.g - 0.02f);
        check(setback.spandrel.g < shaft.spandrel.g - 0.02f);
        check(shaft.spandrel.g < podium.spandrel.g - 0.02f);
    });

auto tBlankStrips = test("Facade/partyWallsHaveNoStrip") = onGpu(
    [](OffscreenView& view)
    {
        auto wall = streetWall(6.f, 20.f, 6);
        wall.elevation = 2;
        wall.frontage = partyWall;

        auto facades =
            FacadeView {view.scene.sampleCount(), meshOf(wall, oldOffice)};
        check(isPlain(facades.imageOf(3.f, 10.f, 6.f, 20.f)));
    });
} // namespace
} // namespace FacadeTests
