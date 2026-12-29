// Ported from city/pavement.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
#include "RoadWear.h"

#include "CutCells.h"
#include "LensCurves.h"
#include "RoadCut.h"

namespace blendiny::Render
{
using namespace eacp::GPU;
using EACPModels::Blocks::ComposedProgram;

namespace
{
// Linear, of GroundCover::Asphalt, and of the scan that the original starts from.
constexpr auto plainAsphalt = Vec3 {0.0953f, 0.0931f, 0.0908f};
constexpr auto meanScannedRock = Vec3 {0.2510f, 0.2340f, 0.2205f};

// Metres from a lane's centre to the middle of a wheel's track, as two parts of the
// original have it.
constexpr auto halfAxle = 0.802f;
constexpr auto halfPressedAxle = 0.806f;

// Metres between long cracks, along the grid's x and y.
constexpr auto crackSpacingX = 3.58f;
constexpr auto crackSpacingY = 5.71f;

Float3 dividedBy(const Float3& colour, const Vec3& divisor)
{
    return float3(
        colour.x() / divisor.x, colour.y() / divisor.y, colour.z() / divisor.z);
}

constexpr auto coverBitStep = (float) firstCoverBit;

constexpr auto wearGridCosine = 0.998027f;
constexpr auto wearGridSine = 0.062791f;

Float2 turnedToGrid(const Float2& world)
{
    return float2(world.x() * wearGridCosine - world.y() * wearGridSine,
                  world.x() * wearGridSine + world.y() * wearGridCosine);
}

Float2 turnedToWorld(const Float2& grid)
{
    return float2(grid.x() * wearGridCosine + grid.y() * wearGridSine,
                  grid.y() * wearGridCosine - grid.x() * wearGridSine);
}

// How far one pixel reaches along a direction on the grid, halved.
Float pixelAcross(const ScannedPlace& place, const Float2& direction)
{
    return (abs(dot(place.stepRight, direction))
            + abs(dot(place.stepDown, direction)))
           * 0.52f;
}

struct LongCracks
{
    LongCracks(const GroundNoiseTaps& taps, const ScannedPlace& place)
    {
        auto ripple = float2(taps.large.z(), taps.large.y()) * 1.64f
                      + float2(taps.wear.z(), taps.wear.x()) * 0.616f
                      + float2(taps.grain.z(), taps.grain.y()) * 0.137f
                      + float2(taps.chips.y(), taps.chips.z()) * 0.039f
                      + float2(taps.grit.x(), taps.grit.z()) * 0.013f
                      - 0.5f * (1.64f + 0.616f + 0.137f + 0.039f + 0.013f);
        auto at = place.grid + ripple;

        toX = abs(fract(at.x() / crackSpacingX) - 0.5f) * crackSpacingX;
        toY = abs(fract(at.y() / crackSpacingY) - 0.5f) * crackSpacingY;
    }

    Float toX;
    Float toY;
};
} // namespace

struct RoadWear::Lane
{
    // Along world x and z, with the driver.
    Float2 direction;

    // Metres to the driver's right of the lane's centre.
    Float across;

    // From 0 to 1.
    Float use;
};

// From 0 to 1 each.
struct RoadWear::TyreMarks
{
    TyreMarks(const Lane& lane, const ScannedPlace& place, const Float& wobble)
    {
        auto toTheRight = float2(0.f - lane.direction.y(), lane.direction.x());
        auto pixel = max(pixelAcross(place, turnedToGrid(toTheRight)), 0.001f);
        auto toTrack = abs(abs(lane.across) - halfPressedAxle - wobble);

        auto wash = 1.f - smoothstep(0.091f, 0.471f + pixel, toTrack);
        auto contact = (1.f - smoothstep(0.077f, 0.186f + pixel, toTrack))
                       * min(0.193f / pixel, 1.f);
        auto centre = 1.f - smoothstep(0.09f, 0.576f + pixel, abs(lane.across));
        auto edge = (1.f - smoothstep(0.013f, 0.054f + pixel, abs(toTrack - 0.081f)))
                    * min(0.054f / pixel, 1.f);

        washContactCentreEdge = float4(wash, contact, centre, edge) * lane.use;
    }

    Float4 washContactCentreEdge;
};

// What wheels leave on the road, all 0 far from any lane.
struct RoadWear::Traffic
{
    Traffic(ComposedProgram& program, const Float& none)
        : pressure(program.var(float4(none, none, none, none)))
        , tracks(program.var(0.f))
        , polish(program.var(0.f))
        , tone(program.var(0.f))
        , warmth(program.var(0.f))
        , laneJoint(program.var(0.f))
        , drips(program.var(0.f))
        , grooves(program.var(0.f))
    {
    }

    Var<Float4> pressure;
    Var<Float> tracks;
    Var<Float> polish;
    Var<Float> tone;
    Var<Float> warmth;
    Var<Float> laneJoint;
    Var<Float> drips;
    Var<Float> grooves;
};

RoadWear::RoadWear()
    : blank(Device::shared().makeTexture({.width = 1, .height = 1},
                                         LaneCell {}.texel.data()))
{
    points = blank;
    lanes = blank;
    origin = Vec2 {};
    lastPoint = Vec2 {};
    isShown = 0.f;
}

void RoadWear::visit(ShaderVisitor& visitor)
{
    visitor("roadWearShown", isShown);
    visitor("roadWearOrigin", origin);
    visitor("roadWearLastPoint", lastPoint);
    visitor("roadWearPoints", points);
    visitor("roadWearLanes", lanes);
    covers.visit(visitor);
}

void RoadWear::show(const RoadWearTextures& textures)
{
    if (!textures.isValid())
        return;

    points = textures.points;
    lanes = textures.lanes;
    origin = textures.origin;
    lastPoint = Vec2 {(float) textures.columns - 1.f, (float) textures.rows - 1.f};
    isShown = 1.f;
}

Float4 RoadWear::pointAt(const Float2& point) const
{
    auto inside = clamp(point, point * 0.f, lastPoint);
    return floor(load(points, toInt(inside), 0) * 255.f + 0.5f);
}

Float2 RoadWear::ageAndWearAt(const Float2& world) const
{
    constexpr auto unsurveyed = 8.f / 15.f;

    auto at = (world - origin) / roadWearSpacing;
    auto corner = floor(at);
    auto within = at - corner;

    auto ageAndWear = [&](float x, float z)
    {
        auto packed =
            pointAt(corner + float2(within.x() * 0.f + x, within.x() * 0.f + z)).w();
        auto age = floor(packed / 16.f);
        return float2(age, packed - age * 16.f) / 15.f;
    };

    auto north = mix(ageAndWear(0.f, 0.f), ageAndWear(1.f, 0.f), within.x());
    auto south = mix(ageAndWear(0.f, 1.f), ageAndWear(1.f, 1.f), within.x());
    return mix(world * 0.f + unsurveyed, mix(north, south, within.y()), isShown);
}

// `at` counts in cells too, and may lie outside the cell.
RoadWear::Lane RoadWear::laneAt(const Float2& cell, const Float2& at) const
{
    constexpr auto cellsPerSide = (float) laneCellsPerBlock;
    constexpr auto blocksPerRow = (float) laneBlocksPerRow;

    auto point = floor(cell / cellsPerSide);
    auto packedBlock = pointAt(point);
    auto highestBits =
        packedBlock.z() - floor(packedBlock.z() / coverBitStep) * coverBitStep;
    auto block = packedBlock.x() + packedBlock.y() * 256.f + highestBits * 65536.f;
    auto blockRow = floor((block + 0.5f) / blocksPerRow);
    auto texel =
        (float2(block - blockRow * blocksPerRow, blockRow) - point) * cellsPerSide
        + cell;

    // Only ever outside where there is no map.
    auto packed =
        floor(load(lanes, toInt(max(texel * isShown, 0.f)), 0) * 255.f + 0.5f);

    auto direction = (packed.xy() - 128.f) / 127.f;
    auto fine = floor(packed.w() / 8.f);
    auto across = (packed.z() * 32.f + fine - 4096.f) / 1024.f;
    auto fromMiddle = (at - cell - 0.5f) * laneCellSize;

    return {direction,
            across + dot(fromMiddle, float2(0.f - direction.y(), direction.x())),
            (packed.w() - fine * 8.f) / (float) LaneCell::mostUse};
}

// See RoadWearMap::addCover().
Bool RoadWear::hasCoverIn(const Float2& cutCell) const
{
    auto middle = turnedToWorld(float2((cutCell.x() + 0.5f) * cutCellWidth,
                                       (cutCell.y() + 0.5f) * cutCellLength));
    auto bits = floor(pointAt(floor((middle - origin) / roadWearSpacing)).z()
                      / coverBitStep);
    auto isOdd = cutCell - floor(cutCell * 0.5f) * 2.f;
    auto bit = (1.f + isOdd.x()) * (1.f + 3.f * isOdd.y());

    return fract(floor(bits / bit) * 0.5f) > 0.25f;
}

WornAsphalt RoadWear::wornAsphalt(ComposedProgram& program,
                                  const Texture2D& noise,
                                  const SamplerBinding& scanSampler,
                                  const GroundNoiseTaps& taps,
                                  const ScannedPlace& place,
                                  const Float2& world,
                                  const Float3& stones) const
{
    auto footprint = ScanFootprint {place};
    auto pixel = footprint.longest;
    auto averagePixel = footprint.average;
    auto& large = taps.large;
    auto& wear = taps.wear;
    auto& grain = taps.grain;
    auto& chips = taps.chips;
    auto& grit = taps.grit;

    auto nearby = 1.f - smoothstep(0.065f, 0.252f, averagePixel);
    auto closeBy = 1.f - smoothstep(0.021f, 0.12f, pixel);

    auto district = GroundNoiseTaps::tapAt(noise, place.grid, pixel, 0.0186f, 29.f);
    auto shiftedPlace = place.grid + float2(grain.y(), grain.w()) * (0.24f / 8.93f);
    auto medium = GroundNoiseTaps::tapAt(noise, shiftedPlace, pixel * 0.742f, 8.93f);

    auto history = ageAndWearAt(world);
    auto condition = history.y();
    auto oxidation =
        clamp(0.713f * history.x()
                  + 0.287f
                        * smoothstep(0.24f,
                                     0.754f,
                                     0.56f * district.x() + 0.32f * district.z()
                                         + 0.12f * large.x()),
              0.f,
              1.f);
    auto mineralAge =
        0.42f * medium.w() + 0.29f * grain.w() + 0.19f * wear.y() + 0.1f * chips.z();
    auto eroded =
        smoothstep(0.571f, 0.782f, mineralAge + 0.172f * (condition - 0.5f));

    auto traffic = Traffic {program, pixel * 0.f};
    auto cells = (world - origin) / laneCellSize;

    auto pressTyres = [&]
    {
        auto corner = floor(cells - 0.5f);
        auto within = cells - corner - 0.5f;
        auto wobble = 0.163f * (large.w() - 0.5f) + 0.031f * (chips.w() - 0.5f);

        auto marks = [&](float x, float z)
        {
            auto cell = corner + float2(within.x() * 0.f + x, within.x() * 0.f + z);
            return TyreMarks {laneAt(cell, cells), place, wobble}
                .washContactCentreEdge;
        };

        auto north = mix(marks(0.f, 0.f), marks(1.f, 0.f), within.x());
        auto south = mix(marks(0.f, 1.f), marks(1.f, 1.f), within.x());
        traffic.pressure = min(mix(north, south, within.y()) * 1.34f, 1.f)
                           * (1.f - smoothstep(0.097f, 0.255f, averagePixel));
    };

    auto rubTyres = [&]
    {
        auto lane = laneAt(floor(cells), cells);
        auto fromCentre = abs(lane.across);
        auto guide = lane.use * (1.f - smoothstep(1.43f, 2.12f, fromCentre))
                     * (1.f - smoothstep(0.158f, 0.384f, averagePixel));

        auto direction = turnedToGrid(lane.direction);
        auto across =
            clamp(pixelAcross(place, float2(0.f - direction.y(), direction.x())),
                  0.001f,
                  pixel * 1.32f);

        // Swipes along the lane, which follow it through bends.
        auto along = select(abs(lane.direction.x()) > abs(lane.direction.y()),
                            place.grid.x(),
                            place.grid.y());
        auto swipesAt = [&](float acrossScale, float alongScale, float offset)
        {
            auto texels = max(across * acrossScale, pixel * alongScale) * 2.f;
            return sampleLevel(
                noise,
                (float2(lane.across * acrossScale, along * alongScale) + offset)
                    / 256.f,
                max(log2(texels), 0.f));
        };
        auto roll = swipesAt(3.95f, 0.136f, 14.f);
        auto drag = swipesAt(25.3f, 0.941f, 8.f);

        auto axle = abs(fromCentre - halfAxle - 0.167f * (large.w() - 0.5f)
                        - 0.122f * (roll.x() - 0.5f) - 0.031f * (medium.y() - 0.5f));
        auto line = (1.f - smoothstep(0.046f, 0.448f + across, axle))
                    * min(0.256f / across, 1.f);
        auto useRate =
            smoothstep(0.22f,
                       0.711f,
                       0.35f * roll.y() + 0.35f * large.z() + 0.3f * district.y());
        auto coat = smoothstep(0.295f,
                               0.659f,
                               0.47f * large.x() + 0.329f * wear.w()
                                   + 0.201f * district.z());
        auto passes = guide * (0.481f + 0.711f * useRate) * (0.633f + 0.561f * coat);
        auto exposure = 0.536f + 0.394f * history.x() + 0.208f * condition;
        auto rubber = groundLineAt(axle - 0.081f, 0.024f, across)
                      * smoothstep(0.389f, 0.789f, roll.y());

        auto drip = smoothstep(0.472f,
                               0.775f,
                               0.38f * wear.y() + 0.32f * medium.x()
                                   + 0.19f * chips.x() + 0.11f * grain.z());
        auto centre = 1.f
                      - smoothstep(0.057f,
                                   0.557f + pixel,
                                   abs(lane.across + 0.47f * (grain.w() - 0.5f)));
        auto edge =
            fromCentre
            - (1.414f + 0.068f * (roll.w() - 0.5f) + 0.017f * (chips.z() - 0.5f));
        auto fringe = groundLineAt(axle - 0.299f, 0.141f, across);

        auto shoulder = 1.f - smoothstep(0.031f, 0.158f + across, axle);
        auto skid =
            smoothstep(0.471f,
                       0.707f,
                       0.381f * roll.x() + 0.364f * wear.z() + 0.255f * large.y());
        auto brake = guide * shoulder * skid * (0.44f + 0.56f * useRate) * nearby;
        auto grooves =
            brake * (0.32f + 0.68f * drag.z()) * (0.763f + 0.294f * medium.x());

        auto swipes = (0.132f + 0.494f * line) * (drag.w() - 0.5f) * nearby
                      - 0.215f * rubber + 0.136f * fringe;
        auto streaks = 0.154f * line * (drag.y() - 0.584f) - 0.113f * rubber;

        traffic.tracks = passes * line * exposure;
        traffic.polish = passes * (0.716f * line + 0.284f * rubber)
                         * (0.51f + 0.43f * roll.w() + 0.16f * drag.y());
        traffic.drips = guide * centre * (0.129f + 0.842f * drip + 0.278f * wear.x())
                        * smoothstep(0.244f, 0.724f, roll.x());
        traffic.laneJoint = guide * groundLineAt(edge, 0.014f, across)
                            * smoothstep(0.38f, 0.7f, large.y())
                            * smoothstep(0.22f, 0.68f, wear.w());
        traffic.warmth = guide * smoothstep(0.41f, 0.8f, large.y())
                         * smoothstep(0.38f, 0.723f, roll.w());
        traffic.grooves = grooves;
        traffic.tone = guide * 0.18f * (roll.z() - 0.5f)
                       + passes * (swipes * exposure + nearby * streaks)
                       - 0.206f * grooves;
    };

    program.ifThen(averagePixel < 0.255f, pressTyres);
    program.ifThen(averagePixel < 0.384f, rubTyres);

    auto cut = RoadCut {noise, place, grain, chips};
    auto intact = (0.63f + 0.37f * smoothstep(0.04f, 0.63f, condition))
                  * (1.f - smoothstep(0.16f, 0.51f, averagePixel));
    auto present = cut.isOpen * intact;
    auto relaid = cut.fill * intact;
    auto seam = cut.rim * intact;
    auto scar = groundLineAt(cut.distance - 0.056f, 0.042f, cut.pixel) * present;

    auto cracks = LongCracks {taps, place};
    auto crackPixel = max((abs(place.stepRight) + abs(place.stepDown)) * 0.54f,
                          float2(averagePixel, averagePixel) * 0.42f);
    auto crack = groundLineAt(cracks.toX, 0.009f, crackPixel.x())
                     * smoothstep(0.47f, 0.715f, wear.x())
                 + groundLineAt(cracks.toY, 0.01f, crackPixel.y())
                       * smoothstep(0.46f, 0.72f, grain.y());

    // Cracks that were filled with tar, which flows out over their edges.
    auto spread = 0.024f + 0.019f * grain.w() + 0.012f * (chips.x() - 0.5f);
    auto tarX = groundLineAt(cracks.toX, spread, crackPixel.x())
                * smoothstep(0.435f, 0.732f, 0.53f * large.z() + 0.47f * wear.x());
    auto tarY = groundLineAt(cracks.toY, spread * 0.68f, crackPixel.y())
                * smoothstep(0.532f, 0.764f, 0.38f * large.z() + 0.62f * wear.y());
    auto sealed =
        max(tarX, tarY) * (0.541f + 0.48f * grain.w()) * (1.f - relaid) * nearby;
    auto spall = groundLineAt(cracks.toX - 0.065f, 0.057f, pixel)
                 * smoothstep(0.58f, 0.82f, wear.x());

    auto oil = taps.damp * smoothstep(0.47f, 0.7f, large.z());
    auto stain = smoothstep(0.513f,
                            0.808f,
                            0.37f * wear.w() + 0.303f * grain.z() + 0.22f * chips.z()
                                + 0.107f * grit.y());
    auto dirt = clamp(0.56f * oil + 0.43f * seam, 0.f, 1.f);
    auto dust =
        smoothstep(0.74f, 0.96f, grit.y()) * smoothstep(0.54f, 0.73f, grain.x());
    auto bond = smoothstep(0.406f,
                           0.706f,
                           0.437f * large.w() + 0.295f * wear.x()
                               + 0.177f * grain.z() + 0.091f * medium.x());

    auto weather = (0.821f + 0.194f * large.w() + 0.127f * wear.x() + 0.084f * bond)
                   * (1.f - (0.158f + 0.223f * condition) * stain);
    auto repair = (1.f - (0.192f + 0.474f * cut.seed.z()) * relaid)
                  * (1.f - (0.31f + 0.263f * wear.w()) * seam + 0.142f * scar);
    auto broken = 1.f
                  - (0.653f * min(crack, 1.f) + 0.214f * spall) * (1.f - relaid)
                        * (0.106f + 0.854f * condition);

    auto pressure = traffic.pressure.get();
    auto printed = smoothstep(
        0.246f, 0.719f, 0.56f * large.y() + 0.28f * wear.w() + 0.16f * grain.w());
    auto rubberPress =
        (0.88f - 0.36f * relaid) * (0.57f + 0.49f * printed + 0.29f * condition);
    auto middleOil =
        pressure.z()
        * smoothstep(0.403f,
                     0.722f,
                     0.528f * wear.z() + 0.228f * grain.y() + 0.244f * large.x());
    auto pressed =
        (0.231f * pressure.x() + 0.124f * pressure.y() + 0.097f * pressure.w())
            * (0.83f + 0.481f * medium.z() + 0.392f * (grit.x() - 0.5f))
        + middleOil * (0.179f + 0.213f * chips.w());

    auto mineral = (grit.z() - 0.5f) * 0.344f + (chips.w() - 0.5f) * 0.245f
                   + (medium.y() - 0.5f) * 0.116f;
    auto tone = 1.029f + traffic.tone.get()
                - (0.324f + 0.153f * condition) * traffic.tracks.get()
                - 0.614f * traffic.laneJoint.get() - 0.106f * traffic.warmth.get()
                - 0.514f * traffic.drips.get();
    auto shade = max(tone + mineral * nearby, 0.253f)
                 * max(1.f - rubberPress * pressed, 0.43f) * repair * weather
                 * broken;

    auto tint =
        stones * scaled(meanScannedRock, shade)
        * blended({0.248f, 0.277f, 0.294f}, {0.493f, 0.512f, 0.521f}, oxidation)
        * blended({0.952f, 0.982f, 1.026f}, {1.093f, 1.026f, 0.933f}, district.w())
        * blended({1.f, 1.f, 1.f}, {1.086f, 0.981f, 0.868f}, middleOil);

    auto tar = scaled({0.013f, 0.014f, 0.016f}, 0.617f + 0.741f * grit.x());
    tint = mix(tint, tar, sealed * 0.812f) * (1.f - 0.308f * dirt)
           * blended({1.f, 1.f, 1.f}, {0.837f, 0.779f, 0.726f}, eroded);
    tint =
        (tint + scaled({0.068f, 0.061f, 0.053f}, dust))
        * blended({1.f, 1.f, 1.f}, {0.857f, 0.802f, 0.767f}, traffic.grooves.get());

    auto thrown =
        groundLineAt(cut.distance - 0.102f, 0.085f, pixel) * present
        * smoothstep(0.526f, 0.731f, grain.x() * 0.46f + chips.w() * 0.54f);
    auto bleeding =
        scar * smoothstep(0.52f, 0.63f, 0.72f * grain.z() + 0.28f * grit.y());
    auto patchTone =
        blended({0.871f, 0.939f, 1.012f}, {1.149f, 1.051f, 0.949f}, cut.seed.y());
    tint = tint * (1.f + 0.25f * thrown - 0.27f * bleeding)
           * mix(patchTone * 0.f + 1.f, patchTone, relaid);

    auto pock = smoothstep(
        0.671f, 0.855f, 0.371f * grit.y() + 0.334f * chips.z() + 0.295f * grain.y());
    auto grease = smoothstep(0.631f,
                             0.749f,
                             0.53f * wear.w() + 0.29f * grain.x() + 0.13f * chips.x()
                                 + 0.05f * grit.x());
    auto greasySpot =
        smoothstep(0.524f,
                   0.721f,
                   0.46f * medium.w() + 0.31f * grain.z() + 0.23f * chips.y())
        * grease;
    auto pores = smoothstep(0.692f, 0.869f, grit.w() + 0.132f * (grain.z() - 0.5f));
    auto flint = smoothstep(0.762f, 0.954f, grit.x() + 0.097f * (chips.w() - 0.5f));
    auto pits =
        min(0.375f * pock + 0.134f * grease + 0.299f * greasySpot + 0.401f * pores,
            0.824f);
    tint = tint * (1.f - closeBy * pits)
           + scaled({0.062f, 0.059f, 0.055f}, 0.836f * flint * closeBy);
    tint = tint * (1.f + 0.294f * (medium.z() - 0.5f) * closeBy * (0.41f + eroded));

    auto polish = traffic.polish.get();
    auto dusty =
        clamp(0.789f - 0.147f * relaid - 0.077f * dirt - 0.215f * seam
                  + 0.155f * (wear.x() - 0.5f) + 0.058f * crack - 0.243f * polish
                  - 0.157f * traffic.drips.get() - 0.137f * traffic.laneJoint.get()
                  + 0.115f * eroded - 0.319f * sealed,
              0.402f,
              0.968f);
    auto roughness =
        clamp(dusty - 0.084f * traffic.grooves.get() - 0.093f * pressure.x()
                  - 0.056f * pressure.y() - 0.082f * middleOil,
              0.349f,
              1.f);

    auto tilt =
        (cut.outwards * (0.155f * seam) - (chips.xy() - 0.5f) * (0.153f * sealed))
        * (0.29f + 0.71f * closeBy);

    auto shownTint = program.var(tint);
    auto shownRoughness = program.var(roughness);
    auto shownRelief = program.var(1.f - 0.47f * polish);
    auto shownTilt = program.var(tilt);
    auto metalness = program.var(0.f);

    auto layCover = [&]
    {
        auto road = RoadSurface {shownTint.get(),
                                 shownRoughness.get(),
                                 shownRelief.get(),
                                 shownTilt.get(),
                                 metalness.get()};
        auto covered = covers.laidInto(road, cut, scanSampler, taps, place);

        shownTint = covered.tint;
        shownRoughness = covered.roughness;
        shownRelief = covered.reliefShare;
        shownTilt = covered.tilt;
        metalness = covered.metalness;
    };

    auto fromCover = max(abs(cut.fromMiddle.x()), abs(cut.fromMiddle.y()));

    program.ifThen(fromCover < RoadCovers::reachOf(cut)
                       && averagePixel < RoadCovers::largestPixel,
                   [&] { program.ifThen(hasCoverIn(cut.cell), layCover); });

    return {dividedBy(shownTint.get(), plainAsphalt),
            shownRoughness.get(),
            shownRelief.get(),
            shownTilt.get(),
            metalness.get()};
}
} // namespace blendiny::Render
