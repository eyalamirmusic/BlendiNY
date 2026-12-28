#include "LeafMask.h"

#include "TreeShapes.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace blendiny::Shapes
{
using eacp::Maths::Vec2;
using World::CrownForm;

namespace
{
constexpr auto halfCovered = 128;
constexpr auto plainTone = 128.f;

// Where a leaf is, from its stalk at 0 to its tip at 1, and sideways in the same
// measure.
struct PlaceOnLeaf
{
    float along = 0.f;
    float across = 0.f;
};

bool isOnOval(const PlaceOnLeaf& place, float halfWidth)
{
    if (place.along <= 0.f || place.along >= 1.f)
        return false;

    auto widestNearTheStalk = std::pow(place.along, 0.75f);
    return std::abs(place.across)
           < halfWidth * std::sin(eacp::Maths::twoPi * 0.5f * widestNearTheStalk);
}

bool isOnFan(const PlaceOnLeaf& place)
{
    constexpr auto stalkEnd = 0.3f;
    constexpr auto halfAngle = 1.05f;
    constexpr auto cleft = 0.12f;

    if (place.along < stalkEnd)
        return place.along > 0.f && std::abs(place.across) < 0.035f;

    auto fromStalk = place.along - stalkEnd;
    auto angle = std::abs(std::atan2(place.across, fromStalk));
    auto radius = std::hypot(place.across, fromStalk);
    auto edge = (1.f - stalkEnd) * (angle < cleft ? 0.72f : 1.f);

    return angle < halfAngle && radius < edge;
}

bool isOnFiveLobes(const PlaceOnLeaf& place)
{
    auto fromMiddle = place.along - 0.45f;
    auto angle = std::atan2(place.across, fromMiddle);
    auto radius = std::hypot(place.across, fromMiddle);

    return radius < 0.52f * (0.7f + 0.3f * std::cos(5.f * angle));
}

struct LeafKind
{
    bool contains(const PlaceOnLeaf& place) const
    {
        switch (form)
        {
            case CrownForm::OpenFan:
                return isOnOval(place, 0.21f);
            case CrownForm::Upright:
                return isOnFan(place);
            case CrownForm::Broad:
                return isOnFiveLobes(place);
            case CrownForm::Ordinary:
                break;
        }

        return isOnOval(place, 0.36f);
    }

    CrownForm form = CrownForm::Ordinary;

    // As shares of the picture's width.
    float length = 0.f;
    float gap = 0.f;

    // Radians between a leaf and the twig that it grows from.
    float spread = 1.f;
};

LeafKind leafKindOf(CrownForm form)
{
    switch (form)
    {
        case CrownForm::OpenFan:
            return {form, 0.105f, 0.02f, 1.05f};
        case CrownForm::Upright:
            return {form, 0.105f, 0.036f, 0.9f};
        case CrownForm::Broad:
            return {form, 0.145f, 0.055f, 0.95f};
        case CrownForm::Ordinary:
            break;
    }

    return {form, 0.11f, 0.034f, 0.9f};
}

Vec2 directionAt(float angle)
{
    return {std::sin(angle), std::cos(angle)};
}

class Painter
{
public:
    Painter(const LeafKind& kindToUse, TreeRandom randomToUse)
        : kind(kindToUse)
        , random(randomToUse)
    {
        level.size = leafMaskSize;
        level.texels.resize(leafMaskSize * leafMaskSize);
    }

    LeafMaskLevel paint()
    {
        constexpr auto stemLength = 0.8f;
        constexpr auto numSideTwigs = 9;
        const auto root = Vec2 {0.5f, 0.f};

        addStem(root, 0.f, stemLength, 0.007f);

        for (auto twig = 0; twig < numSideTwigs; ++twig)
        {
            auto share = (float) twig / (float) (numSideTwigs - 1);
            auto side = twig % 2 == 0 ? 1.f : -1.f;
            auto angle = side * std::lerp(1.25f, 0.6f, share) + between(-0.1f, 0.1f);
            auto length = 0.1f + 0.3f * std::sin(0.55f + 2.1f * share);
            addTwig(
                root + Vec2 {0.f, std::lerp(0.13f, 0.72f, share)}, angle, length);
        }

        addTwig(root + Vec2 {0.f, 0.45f}, 0.f, stemLength - 0.42f);
        return std::move(level);
    }

private:
    float between(float lowest, float highest)
    {
        return std::lerp(lowest, highest, (float) random.next());
    }

    void addTwig(const Vec2& root, float angle, float length)
    {
        addStem(root, angle, length, 0.004f);
        auto side = 1.f;

        for (auto along = 0.35f * kind.gap; along < length; along += kind.gap)
        {
            side = -side;
            auto leafAngle = angle + side * kind.spread * between(0.75f, 1.25f);
            auto leafLength = kind.length * between(0.75f, 1.1f);
            addLeaf(root + directionAt(angle) * along, leafAngle, leafLength);
        }

        addLeaf(root + directionAt(angle) * length, angle, kind.length);
    }

    void addStem(const Vec2& root, float angle, float length, float halfWidth)
    {
        constexpr auto barkTone = 0.6f;

        auto toneAt = [](const PlaceOnLeaf&) { return barkTone; };
        auto isInside = [=](const PlaceOnLeaf& place)
        {
            return place.along > 0.f && place.along < 1.f
                   && std::abs(place.across) * length < halfWidth;
        };

        fill(root, angle, length, isInside, toneAt);
    }

    void addLeaf(const Vec2& root, float angle, float length)
    {
        auto ownTone = between(0.87f, 1.34f);

        auto toneAt = [=](const PlaceOnLeaf& place)
        {
            auto isRib = std::abs(place.across) < 0.03f;
            return ownTone * std::lerp(0.88f, 1.1f, place.along)
                   * (isRib ? 1.14f : 1.f);
        };

        auto isInside = [&](const PlaceOnLeaf& place)
        { return kind.contains(place); };

        fill(root, angle, length, isInside, toneAt);
    }

    template <typename IsInside, typename ToneAt>
    void fill(const Vec2& root,
              float angle,
              float length,
              const IsInside& isInside,
              const ToneAt& toneAt)
    {
        constexpr auto samplesAcross = 4;
        constexpr auto numSamples = samplesAcross * samplesAcross;

        auto forward = directionAt(angle);
        auto sideways = Vec2 {forward.y, -forward.x};
        auto middle = root + forward * (0.5f * length);
        auto reach = 0.8f * length + 1.f / (float) leafMaskSize;

        auto texelOf = [](float place)
        {
            constexpr auto emptyBorder = 3;
            return std::clamp((int) (place * (float) leafMaskSize),
                              emptyBorder,
                              leafMaskSize - 1 - emptyBorder);
        };

        for (auto y = texelOf(middle.y - reach); y <= texelOf(middle.y + reach); ++y)
            for (auto x = texelOf(middle.x - reach); x <= texelOf(middle.x + reach);
                 ++x)
            {
                auto numInside = 0;
                auto tone = 0.f;

                for (auto sample = 0; sample < numSamples; ++sample)
                {
                    auto sampleX = (float) (sample % samplesAcross) + 0.5f;
                    auto sampleY = (float) (sample / samplesAcross) + 0.5f;
                    auto point = Vec2 {(float) x + sampleX / (float) samplesAcross,
                                       (float) y + sampleY / (float) samplesAcross}
                                     / (float) leafMaskSize
                                 - root;
                    auto place = PlaceOnLeaf {
                        (point.x * forward.x + point.y * forward.y) / length,
                        (point.x * sideways.x + point.y * sideways.y) / length};

                    if (!isInside(place))
                        continue;

                    ++numInside;
                    tone += toneAt(place);
                }

                if (numInside > 0)
                    cover(level.texels[y * leafMaskSize + x],
                          (float) numInside / (float) numSamples,
                          tone / (float) numInside);
            }
    }

    static void cover(LeafTexel& texel, float share, float tone)
    {
        auto before = (float) texel.coverage / 255.f;
        auto after = share + before * (1.f - share);
        auto mixed = std::lerp((float) texel.tone, tone * plainTone, share / after);

        texel.coverage = (std::uint8_t) std::lround(after * 255.f);
        texel.tone = (std::uint8_t) std::clamp(std::lround(mixed), 0l, 255l);
    }

    LeafKind kind;
    TreeRandom random;
    LeafMaskLevel level;
};

LeafMaskLevel halved(const LeafMaskLevel& finer)
{
    auto level = LeafMaskLevel {.size = finer.size / 2, .texels = {}};
    level.texels.reserve(level.size * level.size);

    for (auto y = 0; y < level.size; ++y)
        for (auto x = 0; x < level.size; ++x)
        {
            auto coverage = 0;
            auto tone = 0;

            for (auto corner = 0; corner < 4; ++corner)
            {
                auto& texel = finer.at(2 * x + corner % 2, 2 * y + corner / 2);
                coverage += texel.coverage;
                tone += texel.coverage * texel.tone;
            }

            level.texels.add(
                {(std::uint8_t) ((coverage + 2) / 4),
                 (std::uint8_t) (coverage > 0 ? tone / coverage : (int) plainTone)});
        }

    return level;
}

// Of a level whose coverages have been multiplied by a factor.
LeafMaskLevel strengthened(const LeafMaskLevel& level, float factor)
{
    auto result = level;

    for (auto& texel: result.texels)
        texel.coverage = (std::uint8_t) std::lround(
            std::min((float) texel.coverage * factor, 255.f));

    return result;
}

LeafMaskLevel keeping(float share, const LeafMaskLevel& level)
{
    constexpr auto numSteps = 16;
    auto lowest = 0.25f;
    auto highest = 128.f;

    for (auto step = 0; step < numSteps; ++step)
    {
        auto factor = std::sqrt(lowest * highest);
        auto keepsEnough = strengthened(level, factor).shareKept() >= share;
        (keepsEnough ? highest : lowest) = factor;
    }

    return strengthened(level, highest);
}
} // namespace

float LeafMaskLevel::shareKept() const
{
    auto numKept = std::ranges::count_if(texels,
                                         [](const LeafTexel& texel)
                                         { return texel.coverage >= halfCovered; });
    return (float) numKept / (float) texels.size();
}

LeafMask leafMaskOf(CrownForm form)
{
    auto random = TreeRandom {{(float) form + 1.f, 7.f}};
    auto filtered = Painter {leafKindOf(form), random}.paint();
    auto share = filtered.shareKept();
    auto mask = LeafMask {};
    mask.levels.add(filtered);

    while (filtered.size > 1)
    {
        filtered = halved(filtered);
        mask.levels.add(keeping(share, filtered));
    }

    return mask;
}
} // namespace blendiny::Shapes
