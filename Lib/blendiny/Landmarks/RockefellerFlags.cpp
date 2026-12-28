#include "RockefellerGardens.h"
#include "TierStack.h"

#include <array>
#include <cmath>
#include <utility>

// From districts/rockefeller.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md. The flags' colours are our own.
namespace blendiny::Landmarks::RockefellerGardens
{
namespace
{
using eacp::Maths::Vec3;
using Shapes::SrgbColour;
using World::PointXZ;

constexpr auto poleBronze = SrgbColour {0x47, 0x42, 0x3d};
constexpr auto poleFoot = SrgbColour {0x7f, 0x76, 0x5e};
constexpr auto poleCollar = SrgbColour {0x56, 0x4f, 0x42};

constexpr auto white = SrgbColour {0xec, 0xe9, 0xe2};
constexpr auto red = SrgbColour {0xb8, 0x25, 0x2c};
constexpr auto blue = SrgbColour {0x1d, 0x3f, 0x8c};
constexpr auto lightBlue = SrgbColour {0x62, 0xa5, 0xd6};
constexpr auto green = SrgbColour {0x1b, 0x77, 0x47};
constexpr auto yellow = SrgbColour {0xef, 0xc0, 0x2f};
constexpr auto orange = SrgbColour {0xe5, 0x82, 0x2c};
constexpr auto black = SrgbColour {0x23, 0x22, 0x22};

constexpr auto numBands = 3;

struct FlagDesign
{
    // From the top down, or from the pole outwards.
    std::array<SrgbColour, numBands> bands {};
    bool isUpright = false;
};

constexpr auto flagDesigns = std::array {
    FlagDesign {{blue, white, red}, true},
    FlagDesign {{black, red, yellow}, false},
    FlagDesign {{green, white, red}, true},
    FlagDesign {{red, white, red}, false},
    FlagDesign {{green, white, orange}, true},
    FlagDesign {{red, white, blue}, false},
    FlagDesign {{black, yellow, red}, true},
    FlagDesign {{lightBlue, white, lightBlue}, false},
    FlagDesign {{green, white, green}, true},
    FlagDesign {{yellow, blue, red}, false},
    FlagDesign {{red, white, red}, true},
    FlagDesign {{red, white, green}, false},
    FlagDesign {{blue, yellow, red}, true},
    FlagDesign {{blue, black, white}, false},
    FlagDesign {{green, yellow, red}, true},
    FlagDesign {{yellow, green, red}, false},
    FlagDesign {{white, blue, red}, false},
};

// From 0 to 1, and always the same for a pole.
float shareFor(int pole, int salt)
{
    constexpr auto numShares = 97;
    return (float) ((pole * 53 + salt * 31 + pole * pole * 7) % numShares)
           / (float) numShares;
}

struct FlagCloth
{
    explicit FlagCloth(int poleToUse)
        : pole(poleToUse)
        , phase(shareFor(pole, 1) * 6.283f)
        , width(1.497f + shareFor(pole, 2) * 0.091f)
        , height(1.076f + shareFor(pole, 3) * 0.045f)
        , slack(0.334f + shareFor(pole, 4) * 0.253f)
        , gust(0.154f + shareFor(pole, 5) * 0.161f)
    {
    }

    // From the foot of the hoist. `out` is the share from the pole to the loose end,
    // and `up` that from the lower hem.
    Vec3 at(float out, float up) const
    {
        auto fold = phase + out * 8.72f + up * 1.023f;
        auto billow = out * gust * std::sin(fold)
                      + out * 0.061f * (1.f - up) * std::cos(phase + out * 4.2f);
        auto sag =
            out * (out * slack + 0.068f * std::sin(fold) + 0.084f * (1.f - up));

        return {width * out - 0.142f * out * (1.f - up), height * up - sag, billow};
    }

    // Every band has rows of its own, so that its colour ends sharply.
    Loft loft(const FlagDesign& design, const Vec3& hoist, float turn) const
    {
        constexpr auto stepsOut = 6;
        auto rowsPerBand = design.isUpright ? stepsOut / numBands + 1 : 2;
        auto pointsPerRow = design.isUpright ? 3 : stepsOut + 1;
        auto cloth = Loft {.pointsPerRow = pointsPerRow, .isTwoSided = true};
        auto place = Frame {{hoist.x, hoist.z}, turn};

        for (auto band = 0; band < numBands; ++band)
            for (auto row = 0; row < rowsPerBand; ++row)
                for (auto point = 0; point < pointsPerRow; ++point)
                {
                    auto across =
                        ((float) band + (float) row / (float) (rowsPerBand - 1))
                        / (float) numBands;
                    auto along = (float) point / (float) (pointsPerRow - 1);
                    auto local = design.isUpright ? at(across, along)
                                                  : at(along, 1.f - across);
                    auto [x, z] = place.toWorld({local.x, local.z});

                    cloth.points.add({.at = {x, hoist.y + local.y, z},
                                      .colour = design.bands[(std::size_t) band]});
                }

        return cloth;
    }

    int pole = 0;
    float phase = 0.f;
    float width = 0.f;
    float height = 0.f;
    float slack = 0.f;
    float gust = 0.f;
};

struct FlagRaiser
{
    void addPole(PointXZ foot, bool isAmongShrubs = false)
    {
        constexpr auto footWidth = 0.169f;

        auto [x, z] = foot;
        auto pole = (float) numPoles;
        auto top = 6.119f + 0.036f * std::sin(pole * 0.931f);
        auto cloth = FlagCloth {numPoles};
        auto turn = -0.721f + 0.191f * std::sin(pole * 0.584f);

        landmark.thinBars.add({.from = {x, belowThePaving, z},
                               .to = {x, top, z},
                               .thickness = 0.062f,
                               .farThickness = {},
                               .colour = poleBronze,
                               .isRound = true});
        landmark.solids.add(Towers::blockBetween(
            foot, footWidth, footWidth, belowThePaving, 0.11f, poleFoot));
        landmark.solids.add(
            Towers::blockBetween(foot, 0.12f, 0.12f, 0.1f, 0.323f, poleCollar));
        landmark.solids.add(
            {.shape = box({x, top + 0.036f, z}, {0.082f, 0.082f, 0.082f}),
             .colour = brass});
        landmark.solids.add(
            {.shape =
                 cloth.loft(flagDesigns[(std::size_t) numPoles % flagDesigns.size()],
                            {x, top - cloth.height - 0.096f, z},
                            turn),
             .colour = white});

        if (!isAmongShrubs)
            landmark.streetWalls.add(
                Towers::centredBlock(foot, footWidth, footWidth));

        ++numPoles;
    }

    Landmark& landmark;
    int numPoles = 0;
};
} // namespace

void addFlags(Landmark& landmark)
{
    constexpr auto numAtEnds = 24;
    constexpr auto numAtSides = 28;
    constexpr auto numAlongStreets = 14;
    constexpr auto halfOfOpening = 2.9f;

    // The flags beside it would blow into the wall behind Prometheus.
    constexpr auto halfOfWall = 9.8f;

    auto raiser = FlagRaiser {landmark};

    auto addSide = [&](float x, float halfOfGap)
    {
        for (auto index = 0; index < numAtSides; ++index)
        {
            auto z = -24.13f + (float) index * 1.366f;

            if (std::abs(z - rinkMiddle.z) >= halfOfGap)
                raiser.addPole({x, z});
        }
    };

    for (auto z: {-25.8f, 13.62f})
        for (auto index = 0; index < numAtEnds; ++index)
            raiser.addPole({16.15f + 1.344f * (float) index, z});

    addSide(15.89f, halfOfWall);
    addSide(47.66f, halfOfOpening);

    for (auto z: {-35.88f, 24.18f})
        for (auto index = 0; index < numAlongStreets; ++index)
            raiser.addPole({17.6f + (float) index * 2.18f, z}, true);
}
} // namespace blendiny::Landmarks::RockefellerGardens
