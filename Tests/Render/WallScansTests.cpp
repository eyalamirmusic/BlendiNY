// The reference is ported from city/walls.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
#include "FacadeScene.h"

#include <array>
#include <cmath>

using namespace nano;

namespace WallScansTests
{
using namespace RenderTests;
using namespace RenderTests::Facades;
using eacp::GPU::MipChain;
using eacp::Maths::Vec2;

namespace
{
constexpr auto tenementHouse = std::uint8_t {1};
constexpr auto loftBuilding = std::uint8_t {3};
constexpr auto ribbonOffice = std::uint8_t {6};
constexpr auto glassTower = std::uint8_t {7};
constexpr auto brickTint = std::uint8_t {3};
constexpr auto stoneTint = std::uint8_t {20};
constexpr auto paintedTint = std::uint8_t {28};

// Their keys are the same numbers.
constexpr auto clinkerSeed = 5u;
constexpr auto mirroredClinkerSeed = 7u;
constexpr auto commonBrickSeed = 8u;
constexpr auto mirroredCommonBrickSeed = 13u;

constexpr auto footAboveSea = 30.f;

struct Masonry
{
    std::uint8_t type = tenementHouse;
    std::uint8_t tint = brickTint;
    unsigned seed = clinkerSeed;
};

constexpr auto clinkerWall = Masonry {};
constexpr auto commonWall = Masonry {.seed = commonBrickSeed};
constexpr auto ashlarWall = Masonry {.tint = stoneTint};

enum class ScanKind
{
    clinker,
    commonBrick,
    ashlar
};

const WallScanLevels& scanLevels()
{
    static const auto levels = WallScanLevels::embedded();
    return levels;
}

WallRecord blankSection(float width)
{
    auto wall = streetWall(width, 56.f, 17);
    wall.frontage = partyWall;
    wall.floorY = footAboveSea;
    return wall;
}

WallMesh meshWith(const Masonry& masonry, const WallRecord& wall)
{
    auto mesh = meshOf(wall, masonry.type, 0.f, masonry.seed);
    mesh.buildings[0].tint = masonry.tint;
    return mesh;
}

WallMesh blankMasonry(const Masonry& masonry)
{
    return meshWith(masonry, blankSection(100.f));
}

// Green, as shares of the palette colour. Row 0 is the lowest.
struct Shares
{
    float at(int x, int y) const
    {
        return values[(std::size_t) (y * imageSize + x)];
    }

    float mean() const
    {
        auto sum = 0.f;

        for (auto value: values)
            sum += value;

        return sum / (float) values.size();
    }

    float contrast() const
    {
        auto sum = 0.f;
        auto average = mean();

        for (auto value: values)
            sum += (value - average) * (value - average);

        return std::sqrt(sum / (float) values.size()) / average;
    }

    std::array<float, imageSize * imageSize> values {};
};

float meanDifference(const Shares& a, const Shares& b)
{
    auto sum = 0.f;

    for (auto index = std::size_t {0}; index < a.values.size(); ++index)
        sum += std::abs(a.values[index] - b.values[index]);

    return sum / (float) a.values.size();
}

// From -1 to 1, of b moved `lag` pixels towards the start of a.
float likenessOf(const Shares& a, const Shares& b, int lag = 0)
{
    auto meanA = a.mean();
    auto meanB = b.mean();
    auto products = 0.f;
    auto squaresA = 0.f;
    auto squaresB = 0.f;

    for (auto y = 0; y < imageSize; ++y)
        for (auto x = 0; x + lag < imageSize; ++x)
        {
            auto valueA = a.at(x, y) - meanA;
            auto valueB = b.at(x + lag, y) - meanB;
            products += valueA * valueB;
            squaresA += valueA * valueA;
            squaresB += valueB * valueB;
        }

    return products / std::sqrt(squaresA * squaresB);
}

struct Rectangle
{
    float along = 0.f;
    float up = 0.f;
    float width = 0.f;
    float height = 0.f;
};

const auto paletteAlbedo = std::pow((palette.g + 0.055f) / 1.055f, 2.4f);

// A blank glass tower has the same stains on smooth panels.
WallMesh asGlassTower(WallMesh mesh)
{
    mesh.buildings[0].type = glassTower;
    return mesh;
}

struct ScannedView
{
    ScannedView(OffscreenView& view, const WallMesh& mesh)
        : facade(view.scene.sampleCount(), mesh, WallColours::building)
        , tower(view.scene.sampleCount(), asGlassTower(mesh), WallColours::building)
        , scale(view)
    {
    }

    Shares sharesOf(const Rectangle& part) { return sharesIn(facade, part); }

    // What the stains multiply the wall's colour by.
    Shares stainsOf(const Rectangle& part)
    {
        const auto panels = 0.38f + 0.62f * 0.371f / paletteAlbedo;
        auto stains = sharesIn(tower, part);

        for (auto& value: stains.values)
            value /= panels;

        return stains;
    }

    Shares unstainedSharesOf(const Rectangle& part)
    {
        auto shares = sharesOf(part);
        auto stains = stainsOf(part);

        for (auto index = std::size_t {0}; index < shares.values.size(); ++index)
            shares.values[index] /= stains.values[index];

        return shares;
    }

    Shares sharesIn(FacadeView& wall, const Rectangle& part)
    {
        auto image = wall.imageOf(part.along + part.width * 0.5f,
                                  footAboveSea + part.up + part.height * 0.5f,
                                  part.width,
                                  part.height);
        auto shares = Shares {};

        forEachPixel(
            [&](int x, int y)
            {
                auto row = imageSize - 1 - y;
                shares.values[(std::size_t) (row * imageSize + x)] =
                    scale.shareOf(image.at(x, y));
            });

        return shares;
    }

    void showScans() { facade.walls.setWallScans(textures); }

    WallScanTextures textures {scanLevels()};
    FacadeView facade;
    FacadeView tower;
    AlbedoScale scale;
};

float fractionOf(float value)
{
    return value - std::floor(value);
}

float fadedAt(float from, float to, float value)
{
    auto share = std::clamp((value - from) / (to - from), 0.f, 1.f);
    return share * share * (3.f - 2.f * share);
}

using ScanTexel = std::array<float, 4>;

// The largest level at a single point, which repeats.
ScanTexel texelsAt(const MipChain& chain, int size, const Vec2& place)
{
    auto x = fractionOf(place.x) * (float) size - 0.5f;
    auto y = fractionOf(place.y) * (float) size - 0.5f;
    auto left = (int) std::floor(x);
    auto below = (int) std::floor(y);
    auto* bytes = (const std::uint8_t*) chain.level(0);
    auto blended = ScanTexel {};

    for (auto row: {0, 1})
        for (auto column: {0, 1})
        {
            auto share = std::abs(1.f - (float) column - fractionOf(x))
                         * std::abs(1.f - (float) row - fractionOf(y));
            auto texel =
                (below + row + size) % size * size + (left + column + size) % size;

            for (auto channel = 0; channel < 4; ++channel)
                blended[(std::size_t) channel] +=
                    share * (float) bytes[4 * texel + channel] / 255.f;
        }

    return blended;
}

// The original's formulas at single points seen from close up, for a wall whose
// pigment is a share of the palette colour.
struct ReferenceScan
{
    ReferenceScan(ScanKind kindToUse, unsigned seed)
        : kind(kindToUse)
        , key((float) (seed % 103u % 16u))
        , jitter(fractionOf(key * 0.3843f) - 0.5f)
    {
    }

    Vec2 metresPerRepeat() const
    {
        if (kind == ScanKind::ashlar)
            return {3.f, 2.24f + fractionOf(0.37f * key) * 0.81f};

        if (kind == ScanKind::commonBrick)
            return {1.296f, 1.422f};

        return {2.86f, 2.86f};
    }

    Vec2 placeAt(float along, float aboveSea) const
    {
        auto repeat = metresPerRepeat();
        auto flip = std::fmod(key, 2.f) > 0.5f ? -1.f : 1.f;
        auto rate = 1.f + 0.096f * jitter;

        return {along * flip * rate / repeat.x + fractionOf(key * 0.346f),
                aboveSea * rate / repeat.y + fractionOf(key * 0.614f)};
    }

    float shareAt(float along, float aboveSea, float pigment) const
    {
        auto place = placeAt(along, aboveSea);

        if (kind == ScanKind::ashlar)
            return coloured(
                texelsAt(scanLevels().ashlar, ashlarScanSize, place), 0.f, pigment);

        return kind == ScanKind::commonBrick ? commonBrickAt(place, pigment)
                                             : clinkerAt(place, pigment);
    }

    float commonBrickAt(Vec2 place, float pigment) const
    {
        auto course = std::floor(place.y * 20.f);
        auto brick =
            std::floor(place.x * 6.f - 0.223f - fractionOf((course + 1.f) * 0.5f));
        auto x = fractionOf(std::floor(brick * 0.5f) * 0.103f);
        auto y = fractionOf(course * 0.174f);
        auto z = fractionOf(key * 0.143f);
        auto mixed = x * (y + 24.829f) + y * (z + 24.829f) + z * (x + 24.829f);
        x += mixed;
        y += mixed;
        z += mixed;

        place.x += std::floor(fractionOf((x + y) * z) * 6.f) / 6.f;
        place.y += std::floor(fractionOf((x + z) * y) * 10.f) / 10.f;

        return coloured(
            texelsAt(scanLevels().commonBrick, commonBrickScanSize, place),
            fractionOf((y + z) * x) - 0.5f,
            pigment);
    }

    float clinkerAt(Vec2 place, float pigment) const
    {
        auto band =
            fractionOf(std::floor(place.y * 39.f) * 0.414213f + key * 0.733f);
        auto sector = place.x * 0.517f + band;
        auto share = fadedAt(0.232f, 0.264f, std::abs(fractionOf(sector) - 0.5f));

        auto here = texelsAt(scanLevels().clinker, clinkerScanSize, place);
        place.x += band > 0.58f ? -0.186f : 0.186f;
        auto shifted = texelsAt(scanLevels().clinker, clinkerScanSize, place);

        for (auto channel = std::size_t {0}; channel < here.size(); ++channel)
            here[channel] = std::lerp(here[channel], shifted[channel], share);

        return coloured(
            here, (fractionOf(sector * 0.417f + band) - 0.5f) * 0.64f, pigment);
    }

    float coloured(const ScanTexel& texel, float temper, float pigment) const
    {
        auto isAshlar = kind == ScanKind::ashlar;
        auto isCommon = kind == ScanKind::commonBrick;
        auto tone = 0.299f * texel[0] + 0.587f * texel[1] + 0.114f * texel[2];
        auto strength = isAshlar ? 1.61f : isCommon ? 1.53f : 1.71f;
        auto firing = std::clamp(1.f + (tone - 0.5f) * strength, 0.414f, 1.57f);
        auto face = pigment * (firing + temper * 0.371f);

        if (isAshlar)
            return face;

        auto mortar = (1.f - texel[3]) * (isCommon ? 0.96f : 0.91f);
        auto pointing = 0.202f / paletteAlbedo
                        * (0.885f + 0.35f * pigment * paletteAlbedo
                           + 0.89f * (tone - 0.5f) + 0.22f * jitter);
        return std::lerp(face, pointing, mortar);
    }

    ScanKind kind;
    float key;
    float jitter;
};

// Of blank walls.
constexpr auto exposedShare = 0.752f;

Shares referenceShares(ScanKind kind,
                       unsigned seed,
                       const Rectangle& part,
                       const Shares& stains)
{
    auto reference = ReferenceScan {kind, seed};
    auto shares = Shares {};

    forEachPixel(
        [&](int x, int y)
        {
            auto along = part.along + ((float) x + 0.5f) / imageSize * part.width;
            auto up = part.up + ((float) y + 0.5f) / imageSize * part.height;
            shares.values[(std::size_t) (y * imageSize + x)] =
                exposedShare
                * reference.shareAt(along, footAboveSea + up, stains.at(x, y));
        });

    return shares;
}

constexpr auto closePatches = std::array {Rectangle {3.02f, 4.35f, 0.11f, 0.11f},
                                          Rectangle {31.4f, 17.4f, 0.11f, 0.11f},
                                          Rectangle {57.7f, 39.9f, 0.11f, 0.11f}};

// How far the patches are from each scan's reference, at best.
ScanKind closestScan(ScannedView& view, unsigned seed)
{
    auto closest = ScanKind::clinker;
    auto highest = -1.f;

    for (auto kind: {ScanKind::clinker, ScanKind::commonBrick, ScanKind::ashlar})
    {
        auto likeness = 0.f;

        for (const auto& patch: closePatches)
        {
            auto expected = referenceShares(kind, seed, patch, view.stainsOf(patch));
            likeness += likenessOf(view.sharesOf(patch), expected)
                        / (float) closePatches.size();
        }

        std::printf(
            "Wall scan %d for seed %u: %.3f alike\n", (int) kind, seed, likeness);

        if (likeness > highest)
        {
            highest = likeness;
            closest = kind;
        }
    }

    check(highest > 0.95f);
    return closest;
}
} // namespace

auto tWallScanChoice = test("WallScans/theKeyAndTheTintChooseTheScan") = onGpu(
    [](OffscreenView& view)
    {
        struct Expected
        {
            Masonry masonry;
            ScanKind scan;
        };

        for (const auto& [masonry, scan]:
             {Expected {clinkerWall, ScanKind::clinker},
              Expected {{.seed = mirroredClinkerSeed}, ScanKind::clinker},
              Expected {{.type = loftBuilding}, ScanKind::clinker},
              Expected {commonWall, ScanKind::commonBrick},
              Expected {{.seed = mirroredCommonBrickSeed}, ScanKind::commonBrick},
              Expected {ashlarWall, ScanKind::ashlar},
              Expected {{.tint = stoneTint, .seed = commonBrickSeed},
                        ScanKind::ashlar}})
        {
            auto wall = ScannedView {view, blankMasonry(masonry)};
            wall.showScans();
            check(closestScan(wall, masonry.seed) == scan);
        }
    });

auto tWallScanNone = test("WallScans/otherWallsKeepTheirGeneratedPattern") = onGpu(
    [](OffscreenView& view)
    {
        for (const auto& masonry: {Masonry {.type = ribbonOffice},
                                   Masonry {.type = glassTower},
                                   Masonry {.type = ribbonOffice, .tint = stoneTint},
                                   Masonry {.type = loftBuilding, .tint = stoneTint},
                                   Masonry {.tint = paintedTint}})
        {
            auto wall = ScannedView {view, blankMasonry(masonry)};
            auto before = wall.sharesOf({3.f, 4.f, 1.f, 1.f});
            wall.showScans();
            check(meanDifference(before, wall.sharesOf({3.f, 4.f, 1.f, 1.f}))
                  == 0.f);
        }
    });

auto tWallScanFormula = test("WallScans/followTheOriginalPointByPoint") = onGpu(
    [](OffscreenView& view)
    {
        struct Case
        {
            Masonry masonry;
            ScanKind scan;
        };

        for (const auto& [masonry, scan]: {Case {clinkerWall, ScanKind::clinker},
                                           Case {commonWall, ScanKind::commonBrick},
                                           Case {ashlarWall, ScanKind::ashlar}})
        {
            auto wall = ScannedView {view, blankMasonry(masonry)};
            wall.showScans();

            for (const auto& patch: closePatches)
            {
                auto expected =
                    referenceShares(scan, masonry.seed, patch, wall.stainsOf(patch));
                auto difference = meanDifference(wall.sharesOf(patch), expected);
                std::printf("Wall scan %d: off by %.4f\n", (int) scan, difference);
                check(difference < 0.008f);
            }
        }
    });

auto tWallScanAverage = test("WallScans/averageColourIsTheOriginals") = onGpu(
    [](OffscreenView& view)
    {
        struct Case
        {
            Masonry masonry;
            ScanKind scan;
        };

        constexpr auto patchSize = 0.62f;
        constexpr auto numAcross = 6;

        for (const auto& [masonry, scan]: {Case {clinkerWall, ScanKind::clinker},
                                           Case {commonWall, ScanKind::commonBrick},
                                           Case {ashlarWall, ScanKind::ashlar}})
        {
            auto wall = ScannedView {view, blankMasonry(masonry)};
            auto generated = 0.f;
            auto scanned = 0.f;
            auto expected = 0.f;

            auto addTo = [&](float& sum, const auto& sharesOf)
            {
                for (auto row = 0; row < numAcross; ++row)
                    for (auto column = 0; column < numAcross; ++column)
                        sum += sharesOf(Rectangle {10.f + (float) column * patchSize,
                                                   8.f + (float) row * patchSize,
                                                   patchSize,
                                                   patchSize})
                                   .mean()
                               / (numAcross * numAcross);
            };

            auto drawn = [&](const Rectangle& part) { return wall.sharesOf(part); };

            addTo(generated, drawn);
            wall.showScans();
            addTo(scanned, drawn);
            addTo(expected,
                  [&](const Rectangle& part)
                  {
                      return referenceShares(
                          scan, masonry.seed, part, wall.stainsOf(part));
                  });

            std::printf("Wall scan %d: average %.3f, the original's %.3f, generated "
                        "%.3f\n",
                        (int) scan,
                        scanned,
                        expected,
                        generated);
            check(std::abs(scanned - expected) < 0.02f * expected);
        }
    });

auto tWallScanSections = test("WallScans/coursesGoOnAcrossSections") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto seam = 11.37f;
        constexpr auto across = Rectangle {seam - 0.5f, 9.f, 1.f, 1.f};

        for (const auto& masonry: {clinkerWall, commonWall, ashlarWall})
        {
            auto twoSections = meshWith(masonry, blankSection(seam));
            addWall(twoSections, blankSection(30.f), {seam, 0.f, 0.f}, south);

            auto whole = ScannedView {view, blankMasonry(masonry)};
            auto split = ScannedView {view, twoSections};
            auto likeness = [&]
            {
                return likenessOf(whole.unstainedSharesOf(across),
                                  split.unstainedSharesOf(across));
            };

            auto generated = likeness();
            whole.showScans();
            split.showScans();
            auto scanned = likeness();

            std::printf("Wall in two sections: %.3f alike, generated %.3f\n",
                        scanned,
                        generated);
            check(scanned > 0.97f);
            check(generated < scanned);
        }
    });

auto tWallScanFade = test("WallScans/fadeIntoTheGeneratedPattern") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto fadeStart = 0.049f;
        constexpr auto fadeEnd = 0.19f;

        for (const auto& masonry: {clinkerWall, commonWall, ashlarWall})
        {
            auto scannedWall = ScannedView {view, blankMasonry(masonry)};
            auto plainWall = ScannedView {view, blankMasonry(masonry)};
            scannedWall.showScans();

            auto patchFor = [](float pixel)
            {
                auto size = pixel * imageSize;
                return Rectangle {20.f, 20.f, size, size};
            };

            auto start = scannedWall.sharesOf(patchFor(0.02f));
            auto meanBefore = start.mean();
            auto contrastBefore = start.contrast();

            for (auto pixel = 0.022f; pixel < 0.3f; pixel *= 1.1f)
            {
                auto shares = scannedWall.sharesOf(patchFor(pixel));
                auto mean = shares.mean();
                auto contrast = shares.contrast();

                check(std::abs(mean - meanBefore) < 0.025f);
                check(std::abs(contrast - contrastBefore) < 0.025f);
                meanBefore = mean;
                contrastBefore = contrast;

                if (pixel > fadeEnd)
                    check(meanDifference(shares, plainWall.sharesOf(patchFor(pixel)))
                          == 0.f);
            }

            auto patch = patchFor(fadeStart);
            std::printf("Wall scan where it starts to fade: average %.3f, generated "
                        "%.3f\n",
                        scannedWall.sharesOf(patch).mean(),
                        plainWall.sharesOf(patch).mean());
        }
    });

auto tWallScanRepeats = test("WallScans/doNotRepeatInNeighbouringBays") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto width = 1.6f;
        constexpr auto numRows = 6;

        auto likenessAfter = [&](ScannedView& wall, float metres)
        {
            auto sum = 0.f;

            for (auto row = 0; row < numRows; ++row)
            {
                auto part = Rectangle {12.f, 5.f + (float) row * 1.7f, width, width};
                auto next = part;
                next.along += metres;
                sum += likenessOf(wall.sharesOf(part), wall.sharesOf(next));
            }

            return sum / numRows;
        };

        struct Case
        {
            Masonry masonry;
            ScanKind scan;
            float most;
        };

        for (const auto& [masonry, scan, most]:
             {Case {clinkerWall, ScanKind::clinker, 0.8f},
              Case {commonWall, ScanKind::commonBrick, 0.6f}})
        {
            auto wall = ScannedView {view, blankMasonry(masonry)};
            wall.showScans();

            auto reference = ReferenceScan {scan, masonry.seed};
            auto repeat =
                1.f
                / (reference.placeAt(1.f, 0.f).x - reference.placeAt(0.f, 0.f).x);

            for (auto times: {1.f, 2.f, 3.f})
            {
                auto likeness = likenessAfter(wall, std::abs(repeat) * times);
                std::printf("Wall scan %d: %.3f alike after %.2f m\n",
                            (int) scan,
                            likeness,
                            std::abs(repeat) * times);
                check(likeness < most);
            }
        }
    });

auto tWallScanWindows = test("WallScans/leaveGlassAndTrimAlone") = onGpu(
    [](OffscreenView& view)
    {
        auto linearGreen = [](const Color& colour)
        { return std::pow((colour.g + 0.055f) / 1.055f, 2.4f); };
        auto scale = AlbedoScale {view};

        for (const auto& masonry: {clinkerWall, commonWall, ashlarWall})
        {
            auto mesh = meshWith(masonry, streetWall(31.f, 35.f, 11));
            auto partImage = [&](WallColours colours)
            {
                auto facade = FacadeView {view.scene.sampleCount(), mesh, colours};
                return facade.imageOf(15.5f, 17.5f, 5.f, 5.f);
            };

            auto windows = partImage(WallColours::windows);
            auto trim = partImage(WallColours::trim);
            auto textures = WallScanTextures {scanLevels()};
            auto facade =
                FacadeView {view.scene.sampleCount(), mesh, WallColours::building};
            auto before = facade.imageOf(15.5f, 17.5f, 5.f, 5.f);
            facade.walls.setWallScans(textures);
            auto after = facade.imageOf(15.5f, 17.5f, 5.f, 5.f);

            struct Count
            {
                float changedShare() const { return (float) changed / (float) all; }

                int all = 0;
                int changed = 0;
            };

            // Pixels that show nothing but this part.
            auto changesOf = [&](const Image& parts, const Color& partColour)
            {
                auto share = linearGreen(partColour) / linearGreen(palette);
                auto count = Count {};

                forEachPixel(
                    [&](int x, int y)
                    {
                        if (std::abs(scale.shareOf(parts.at(x, y)) - share) > 0.012f)
                            return;

                        ++count.all;
                        count.changed += eacp::Testing::isNearColor(
                                             before.at(x, y), after.at(x, y), 0.004f)
                                             ? 0
                                             : 1;
                    });

                return count;
            };

            auto glass = changesOf(windows, windowPartColour(WindowPart::glass));
            auto dressings = changesOf(trim, trimPartColour(TrimPart::trim));
            auto backing = changesOf(trim, trimPartColour(TrimPart::backing));

            std::printf(
                "Wall scan by windows: %d pixels of glass, %d of trim, %d of "
                "wall, of which %.2f changed\n",
                glass.all,
                dressings.all,
                backing.all,
                backing.changedShare());
            check(glass.all > 100);
            check(glass.changed == 0);
            check(dressings.all > 20);
            check(dressings.changed == 0);
            check(backing.all > 100);
            check(backing.changedShare() > 0.4f);
        }
    });
} // namespace WallScansTests
