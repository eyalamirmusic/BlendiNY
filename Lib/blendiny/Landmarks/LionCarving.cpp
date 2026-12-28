#include "LionCarving.h"

#include <utility>

// From districts/librarySculpture.js in Blendi's Manhattan, MIT License, Copyright
// (c) 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks::LionCarving
{
namespace
{
constexpr auto pedestalTop = 4.064f;

LockPoint lockPointAt(const LockPath& path, int row, int numRows)
{
    return LibertySculpt::alongTable(path, (float) row / (float) numRows);
}

Vec3 middleOf(const LockPoint& point)
{
    return {point[0], point[1], point[2]};
}
} // namespace

LockPath lockOnSide(LockPath path, float side, float middle)
{
    for (auto& point: path)
        point[0] = middle + side * point[0];

    return path;
}

Sections sectionsOnSide(Sections sections, float side, float middle)
{
    for (auto& section: sections)
        section[4] = middle + side * section[4];

    return sections;
}

void Carver::addSections(const Sections& sections, const Finish& finish)
{
    auto loft =
        Loft {.pointsPerRow = finish.sides, .rowsAreRings = true, .hasCaps = true};
    auto numRows = (sections.size() - 1) * finish.rowsPerStep;

    for (auto row = 0; row <= numRows; ++row)
    {
        auto [z, width, bottom, top, middle] =
            LibertySculpt::alongTable(sections, (float) row / (float) numRows);

        for (auto side = 0; side < finish.sides; ++side)
        {
            auto turn =
                LibertySculpt::fullTurn * (float) side / (float) finish.sides;
            auto climb = 0.5f + 0.5f * std::sin(turn);
            addPoint(loft,
                     {middle + width * std::cos(turn),
                      bottom + (top - bottom) * climb,
                      z},
                     finish.light);
        }
    }

    add(std::move(loft));
}

void Carver::addLock(const LockPath& path, const Finish& finish)
{
    using eacp::Maths::normalize;

    auto rounded = path;

    for (auto& point: rounded)
        if (point[4] == 0.f)
            point[4] = point[3];

    auto loft =
        Loft {.pointsPerRow = finish.sides, .rowsAreRings = true, .hasCaps = true};
    auto numRows = (path.size() - 1) * finish.rowsPerStep;
    auto across = Vec3 {};

    for (auto row = 0; row <= numRows; ++row)
    {
        auto point = lockPointAt(rounded, row, numRows);
        auto before = lockPointAt(rounded, std::max(0, row - 1), numRows);
        auto after = lockPointAt(rounded, std::min(numRows, row + 1), numRows);
        auto along = normalize(middleOf(after) - middleOf(before));

        if (row == 0)
        {
            constexpr auto nearlyLevel = 0.839f;
            across = std::abs(along.x) > nearlyLevel ? Vec3 {0.f, 1.f, 0.f}
                                                     : Vec3 {1.f, 0.f, 0.f};
        }

        across = normalize(across - along * dot(across, along));
        auto upwards = cross(along, across);

        for (auto side = 0; side < finish.sides; ++side)
        {
            auto turn =
                LibertySculpt::fullTurn * (float) side / (float) finish.sides;
            auto ridge =
                finish.grooves == 0
                    ? 0.f
                    : std::sin(turn * (float) finish.grooves + 0.212f * (float) row);
            auto width = point[3] * (1.f + 0.086f * ridge) * std::cos(turn);
            auto depth = point[4] * (1.f + 0.121f * ridge) * std::sin(turn);

            addPoint(loft,
                     middleOf(point) + across * width + upwards * depth,
                     finish.light * (1.f + 0.102f * ridge));
        }
    }

    add(std::move(loft));
}

void Carver::addLump(const Lump& lump)
{
    constexpr auto sides = 6;
    constexpr auto profile = std::array {std::pair {-1.f, 0.f},
                                         std::pair {-0.731f, 0.682f},
                                         std::pair {-0.149f, 0.982f},
                                         std::pair {0.49f, 0.887f},
                                         std::pair {0.858f, 0.502f},
                                         std::pair {1.f, 0.f}};

    auto loft = Loft {.pointsPerRow = sides, .rowsAreRings = true};
    auto cosine = std::cos(lump.tilt);
    auto sine = std::sin(lump.tilt);

    for (auto [height, reach]: profile)
        for (auto side = 0; side < sides; ++side)
        {
            auto turn = LibertySculpt::fullTurn * (float) side / (float) sides;
            auto up = lump.radii.y * height;
            auto out = lump.radii.x * reach * std::cos(turn);

            addPoint(loft,
                     lump.middle
                         + Vec3 {out * cosine + up * sine,
                                 up * cosine - out * sine,
                                 -lump.radii.z * reach * std::sin(turn)},
                     lump.light);
        }

    add(std::move(loft));
}

void Carver::addPoint(Loft& loft, const Vec3& point, float light) const
{
    auto contactShadow = 1.f - 0.372f * std::clamp(1.f - 14.f * point.y, 0.f, 1.f);
    auto at = reshaped(point);

    loft.points.add({{at.x, at.y + pedestalTop, at.z},
                     LibertySculpt::inLight(roseMarble, light * contactShadow)});
}

void Carver::add(Loft loft)
{
    solids.add({.shape = std::move(loft), .colour = roseMarble});
}

// The face is seen from below the paws, so its cheeks come forward with the muzzle.
// The front toes spread.
Vec3 Carver::reshaped(Vec3 point) const
{
    auto [x, y, z] = point;

    if (facial > 0.f)
    {
        auto along = std::clamp((z - 0.431f) * 1.46f, 0.f, 1.f);
        auto share = along * along * (3.f - 2.f * along) * facial;
        auto height = y - 1.412f;
        auto nod = lion < 0.f ? 0.122f : 0.086f;

        return {x + share * (x * 0.133f - lion * 0.034f),
                y + share * (height * 0.107f - (z - 0.536f) * nod),
                z + share * (0.139f + 0.206f * height)};
    }

    if (z > 1.391f && y < 0.349f)
    {
        auto share = std::min(1.f, (z - 1.391f) / 0.182f);
        auto middleOfPaw = x > 0.f ? 0.39f : -0.39f;

        return {
            x + 0.091f * share * (x - middleOfPaw), y * (1.f + 0.211f * share), z};
    }

    return point;
}
} // namespace blendiny::Landmarks::LionCarving
