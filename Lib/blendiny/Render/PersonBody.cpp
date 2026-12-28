// The clothes and bags are ported from Manhattan's parts/walkers.js, Copyright (c) 2026
// Blendi, under the MIT License. See THIRD_PARTY.md.

#include "PersonBody.h"

#include "PersonHem.h"
#include "PersonPieces.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace blendiny::Render
{
using namespace Pedestrians;

namespace
{
using RingSpan = std::span<const Ring>;

RingSpan spanOf(const Rings& rings)
{
    return {rings.data(), (std::size_t) rings.size()};
}

Rings resized(RingSpan rings, float width, float depth)
{
    auto changed = Rings {};

    for (auto ring: rings)
    {
        ring.halfWidth *= width;
        ring.halfDepth *= depth;
        changed.add(ring);
    }

    return changed;
}

struct Limb
{
    Bone bone(Bone rightBone) const
    {
        constexpr auto bonesPerSide = (int) Bone::LeftThigh - (int) Bone::RightThigh;
        return isLeft ? (Bone) ((int) rightBone + bonesPerSide) : rightBone;
    }

    float sideOf(Bone rightBone, Outfit outfit) const
    {
        return restPivotOf(bone(rightBone), outfit).x;
    }

    bool isLeft = false;
};

constexpr auto torsoRoundness = 0.82f;
constexpr auto torsoRings = std::array {Ring {0.85f, 0.194f, 0.16f, 0.f, 0.f},
                                        Ring {0.95f, 0.176f, 0.134f, 0.f, 0.f},
                                        Ring {1.07f, 0.147f, 0.107f, 0.f, 0.5f},
                                        Ring {1.17f, 0.152f, 0.112f, 0.004f, 1.f},
                                        Ring {1.29f, 0.171f, 0.122f, 0.008f, 1.f},
                                        Ring {1.38f, 0.19f, 0.109f, 0.004f, 1.f},
                                        Ring {1.427f, 0.186f, 0.079f, 0.f, 1.f},
                                        Ring {1.453f, 0.145f, 0.069f, 0.f, 1.f},
                                        Ring {1.48f, 0.076f, 0.062f, 0.f, 1.f}};

constexpr auto longCoatRings = std::array {Ring {0.618f, 0.228f, 0.19f, -0.004f},
                                           Ring {0.78f, 0.208f, 0.17f, -0.004f},
                                           Ring {0.92f, 0.19f, 0.145f, -0.002f},
                                           Ring {1.07f, 0.168f, 0.122f, 0.f, 0.5f},
                                           Ring {1.17f, 0.169f, 0.124f, 0.004f, 1.f},
                                           Ring {1.29f, 0.186f, 0.133f, 0.008f, 1.f},
                                           Ring {1.38f, 0.202f, 0.12f, 0.004f, 1.f},
                                           Ring {1.432f, 0.194f, 0.091f, 0.f, 1.f},
                                           Ring {1.46f, 0.15f, 0.08f, 0.f, 1.f},
                                           Ring {1.488f, 0.08f, 0.07f, 0.f, 1.f}};

class BodyBuilder
{
public:
    explicit BodyBuilder(PersonBodyKind kind)
        : outfit(kind.outfit)
        , isClose(kind.detail == PersonDetail::Close)
        , pieces(kind.detail)
        , buildWidth(restPivotOf(Bone::LeftUpperArm, outfit).x
                     / restPivotOf(Bone::LeftUpperArm, Outfit::CapAndJacket).x)
        , torso(torsoOfOutfit())
    {
    }

    PersonBody build()
    {
        addTrunk();
        addHead();

        for (auto isLeft: {false, true})
        {
            addLeg({isLeft});
            addArm({isLeft});
        }

        addExtras();
        return pieces.build();
    }

private:
    bool hasShortSleeves() const
    {
        return outfit == Outfit::ToteBag || outfit == Outfit::Shorts
               || outfit == Outfit::CapAndBag;
    }

    bool hasCap() const
    {
        return outfit == Outfit::CapAndJacket || outfit == Outfit::CapAndBag;
    }

    bool hasSkirt() const { return outfit == Outfit::JacketAndSkirt; }
    bool hasShorts() const { return outfit == Outfit::Shorts; }
    bool hasBoots() const { return hasHem(outfit); }

    // Shoulders differ between the outfits, and hips do not.
    Rings fitted(RingSpan rings) const
    {
        constexpr auto hips = 0.95f;
        constexpr auto chest = 1.25f;
        auto changed = Rings {};

        for (auto ring: rings)
        {
            const auto part =
                std::clamp((ring.height - hips) / (chest - hips), 0.f, 1.f);
            ring.halfWidth *= std::lerp(1.f, buildWidth, part);
            changed.add(ring);
        }

        return changed;
    }

    Rings torsoOfOutfit() const
    {
        if (outfit == Outfit::LongCoat)
            return fitted(longCoatRings);

        auto rings = fitted(torsoRings);

        if (outfit == Outfit::GymClothes || outfit == Outfit::JacketAndSkirt)
        {
            const auto hem = outfit == Outfit::GymClothes ? 0.99f : 0.93f;
            auto shorter = Rings {};
            shorter.add(ringAt(spanOf(rings), hem));

            for (const auto& ring: rings)
                if (ring.height > hem)
                    shorter.add(ring);

            return shorter;
        }

        return rings;
    }

    void addTrunk()
    {
        constexpr auto sides = 12;
        constexpr auto pelvis = std::array {Ring {0.815f, 0.07f, 0.065f},
                                            Ring {0.84f, 0.125f, 0.092f},
                                            Ring {0.93f, 0.15f, 0.105f},
                                            Ring {1.02f, 0.142f, 0.1f}};
        constexpr auto skirt = std::array {Ring {0.584f, 0.23f, 0.188f},
                                           Ring {0.684f, 0.214f, 0.172f},
                                           Ring {0.846f, 0.19f, 0.142f},
                                           Ring {0.92f, 0.169f, 0.122f},
                                           Ring {1.f, 0.135f, 0.09f}};
        constexpr auto collar = std::array {Ring {1.455f, 0.07f, 0.068f, 0.004f},
                                            Ring {1.497f, 0.059f, 0.06f, 0.008f}};

        if (hasSkirt())
            pieces.add({.part = PersonPart::Trousers,
                        .bones = Bones {Bone::Hips},
                        .sides = 16,
                        .hasHem = true},
                       skirt);
        else if (!hasHem(outfit))
            pieces.add({.part = PersonPart::Trousers,
                        .bones = Bones {Bone::Hips},
                        .sides = sides},
                       pelvis);

        pieces.add({.part = PersonPart::Top,
                    .bones = {Bone::Hips, Bone::Chest},
                    .sides = outfit == Outfit::LongCoat ? 16 : sides,
                    .roundness = torsoRoundness,
                    .hasHem = outfit == Outfit::LongCoat},
                   spanOf(torso));

        if (isClose)
            pieces.add({.part = PersonPart::Shirt,
                        .bones = Bones {Bone::Chest},
                        .sides = sides},
                       collar);
    }

    void addHead()
    {
        constexpr auto neck = std::array {Ring {1.45f, 0.052f, 0.052f, 0.004f, 0.f},
                                          Ring {1.505f, 0.049f, 0.05f, 0.01f, 0.5f},
                                          Ring {1.58f, 0.05f, 0.052f, 0.015f, 1.f}};
        constexpr auto skull = std::array {Ring {1.541f, 0.024f, 0.022f, 0.079f},
                                           Ring {1.556f, 0.043f, 0.046f, 0.056f},
                                           Ring {1.594f, 0.062f, 0.073f, 0.037f},
                                           Ring {1.65f, 0.073f, 0.092f, 0.022f},
                                           Ring {1.705f, 0.074f, 0.095f, 0.018f},
                                           Ring {1.75f, 0.062f, 0.078f, 0.016f},
                                           Ring {1.777f, 0.036f, 0.045f, 0.014f}};
        constexpr auto nose = std::array {Ring {1.625f, 0.011f, 0.014f, 0.117f},
                                          Ring {1.637f, 0.013f, 0.019f, 0.117f},
                                          Ring {1.677f, 0.007f, 0.007f, 0.112f}};

        const auto head = Bones {Bone::Head};
        pieces.add({.part = PersonPart::Skin,
                    .bones = {Bone::Chest, Bone::Head},
                    .sides = 8},
                   neck);
        pieces.add({.part = PersonPart::Skin, .bones = head, .sides = 12}, skull);

        if (isClose)
            pieces.add({.part = PersonPart::Skin, .bones = head, .sides = 6}, nose);

        if (hasCap())
            addCap();
        else
            addHair();
    }

    void addHair()
    {
        constexpr auto hair = std::array {Ring {1.573f, 0.05f, 0.036f, -0.03f},
                                          Ring {1.6f, 0.07f, 0.062f, -0.018f},
                                          Ring {1.65f, 0.081f, 0.084f, -0.008f},
                                          Ring {1.705f, 0.083f, 0.096f, 0.002f},
                                          Ring {1.742f, 0.074f, 0.094f, 0.012f},
                                          Ring {1.774f, 0.05f, 0.064f, 0.01f},
                                          Ring {1.789f, 0.022f, 0.029f, 0.008f}};

        pieces.add(
            {.part = PersonPart::Hair, .bones = Bones {Bone::Head}, .sides = 12},
            hair);
    }

    void addCap()
    {
        constexpr auto hair = std::array {Ring {1.573f, 0.05f, 0.036f, -0.03f},
                                          Ring {1.6f, 0.07f, 0.062f, -0.018f},
                                          Ring {1.65f, 0.08f, 0.078f, -0.01f},
                                          Ring {1.69f, 0.074f, 0.076f, 0.f}};
        constexpr auto crown = std::array {Ring {1.658f, 0.091f, 0.11f, 0.017f},
                                           Ring {1.7f, 0.094f, 0.113f, 0.018f},
                                           Ring {1.735f, 0.087f, 0.104f, 0.018f},
                                           Ring {1.765f, 0.067f, 0.081f, 0.017f},
                                           Ring {1.784f, 0.037f, 0.045f, 0.015f},
                                           Ring {1.791f, 0.013f, 0.016f, 0.014f}};
        constexpr auto brim = std::array {Ring {1.66f, 0.074f, 0.08f, 0.132f},
                                          Ring {1.671f, 0.071f, 0.077f, 0.128f}};

        const auto head = Bones {Bone::Head};
        pieces.add({.part = PersonPart::Hair, .bones = head, .sides = 12}, hair);
        pieces.add({.part = PersonPart::Accent, .bones = head, .sides = 12}, crown);
        pieces.add({.part = PersonPart::Accent, .bones = head, .sides = 12}, brim);
    }

    Piece legPiece(const Limb& limb, PersonPart part) const
    {
        const auto side = limb.sideOf(Bone::RightThigh, outfit);
        return {.part = part,
                .bones = {limb.bone(Bone::RightThigh), limb.bone(Bone::RightShin)},
                .sides = 10,
                .sideAtFirst = side,
                .sideAtLast = side};
    }

    void addLeg(const Limb& limb)
    {
        if (hasSkirt() || hasShorts())
            addBareLeg(limb);
        else
            addTrouserLeg(limb);

        if (hasBoots())
            addBootShaft(limb);

        addShoe(limb);
    }

    void addTrouserLeg(const Limb& limb)
    {
        constexpr auto trousers =
            std::array {Ring {0.052f, 0.05f, 0.058f, -0.004f, 1.f},
                        Ring {0.13f, 0.049f, 0.056f, -0.004f, 1.f},
                        Ring {0.32f, 0.056f, 0.065f, -0.008f, 1.f},
                        Ring {0.455f, 0.056f, 0.062f, 0.f, 0.85f},
                        Ring {0.494f, 0.058f, 0.064f, 0.003f, 0.5f},
                        Ring {0.533f, 0.06f, 0.067f, 0.003f, 0.15f},
                        Ring {0.7f, 0.075f, 0.083f, 0.003f, 0.f},
                        Ring {0.82f, 0.074f, 0.072f, 0.f, 0.f},
                        Ring {0.92f, 0.045f, 0.045f, 0.f, 0.f}};

        const auto piece = legPiece(limb, PersonPart::Trousers);

        if (hasBoots())
        {
            const auto intoBoots = RingSpan {trousers}.subspan(1);
            pieces.add(piece, spanOf(resized(intoBoots, 0.92f, 0.94f)));
        }
        else if (outfit == Outfit::GymClothes)
            pieces.add(piece, spanOf(resized(trousers, 0.88f, 0.92f)));
        else
            pieces.add(piece, trousers);
    }

    void addBareLeg(const Limb& limb)
    {
        constexpr auto leg =
            std::array {Ring {0.085f, 0.034f, 0.043f, -0.002f, 1.f},
                        Ring {0.227f, 0.042f, 0.053f, -0.008f, 1.f},
                        Ring {0.279f, 0.053f, 0.068f, -0.014f, 1.f},
                        Ring {0.339f, 0.059f, 0.073f, -0.014f, 1.f},
                        Ring {0.408f, 0.053f, 0.063f, -0.005f, 0.967f},
                        Ring {0.456f, 0.049f, 0.056f, 0.004f, 0.803f},
                        Ring {0.497f, 0.055f, 0.063f, 0.012f, 0.451f},
                        Ring {0.54f, 0.058f, 0.068f, 0.007f, 0.12f},
                        Ring {0.62f, 0.066f, 0.078f, 0.003f, 0.f},
                        Ring {0.74f, 0.07f, 0.08f, 0.f, 0.f}};
        constexpr auto shorts = std::array {Ring {0.602f, 0.086f, 0.1f, 0.003f},
                                            Ring {0.7f, 0.087f, 0.098f, 0.f},
                                            Ring {0.82f, 0.08f, 0.082f, 0.f},
                                            Ring {0.92f, 0.05f, 0.05f, 0.f}};
        constexpr auto sock = std::array {Ring {0.064f, 0.039f, 0.05f, 0.f},
                                          Ring {0.118f, 0.04f, 0.052f, -0.003f},
                                          Ring {0.174f, 0.044f, 0.057f, -0.005f}};

        pieces.add(legPiece(limb, PersonPart::Skin), leg);

        if (!hasShorts())
            return;

        auto thigh = legPiece(limb, PersonPart::Trousers);
        thigh.bones = Bones {limb.bone(Bone::RightThigh)};
        pieces.add(thigh, shorts);

        auto shin = legPiece(limb, PersonPart::Soles);
        shin.bones = Bones {limb.bone(Bone::RightShin)};
        pieces.add(shin, sock);
    }

    void addBootShaft(const Limb& limb)
    {
        constexpr auto shaft = std::array {Ring {0.064f, 0.043f, 0.057f, 0.f},
                                           Ring {0.118f, 0.053f, 0.066f, -0.003f},
                                           Ring {0.248f, 0.064f, 0.079f, -0.009f}};

        auto piece = legPiece(limb, PersonPart::Shoes);
        piece.bones = Bones {limb.bone(Bone::RightShin)};
        pieces.add(piece, shaft);
    }

    void addShoe(const Limb& limb)
    {
        constexpr auto sole = std::array {Ring {0.f, 0.043f, 0.128f, 0.057f},
                                          Ring {0.022f, 0.046f, 0.131f, 0.057f}};
        constexpr auto upper = std::array {Ring {0.02f, 0.044f, 0.127f, 0.056f},
                                           Ring {0.045f, 0.041f, 0.108f, 0.056f},
                                           Ring {0.07f, 0.034f, 0.066f, 0.03f},
                                           Ring {0.1f, 0.028f, 0.03f, 0.002f}};

        auto shoe = legPiece(limb, PersonPart::Shoes);
        shoe.bones = Bones {limb.bone(Bone::RightShoe)};
        pieces.add(shoe, upper);
        shoe.part = PersonPart::Soles;
        pieces.add(shoe, sole);
    }

    // The arm's middle leans from the hand to the shoulder.
    Piece armPiece(const Limb& limb, PersonPart part, RingSpan rings) const
    {
        constexpr auto wrist = 0.915f;
        constexpr auto shoulderTop = 1.431f;
        const auto hand = limb.sideOf(Bone::RightForearm, outfit);
        const auto shoulder = limb.sideOf(Bone::RightUpperArm, outfit);

        auto sideAt = [&](const Ring& ring)
        {
            return std::lerp(
                hand, shoulder, (ring.height - wrist) / (shoulderTop - wrist));
        };

        return {
            .part = part,
            .bones = {limb.bone(Bone::RightUpperArm), limb.bone(Bone::RightForearm)},
            .sides = 8,
            .sideAtFirst = sideAt(rings.front()),
            .sideAtLast = sideAt(rings.back())};
    }

    void addArm(const Limb& limb)
    {
        constexpr auto sleeve =
            std::array {Ring {0.915f, 0.032f, 0.036f, 0.f, 1.f},
                        Ring {1.02f, 0.036f, 0.041f, 0.f, 1.f},
                        Ring {1.145f, 0.04f, 0.045f, 0.f, 0.85f},
                        Ring {1.177f, 0.041f, 0.046f, 0.f, 0.5f},
                        Ring {1.209f, 0.043f, 0.047f, 0.f, 0.15f},
                        Ring {1.33f, 0.049f, 0.055f, 0.f, 0.f},
                        Ring {1.4f, 0.047f, 0.056f, 0.f, 0.f},
                        Ring {1.431f, 0.031f, 0.041f, 0.f, 0.f}};
        constexpr auto shortSleeve = std::array {Ring {1.25f, 0.054f, 0.06f},
                                                 Ring {1.33f, 0.052f, 0.059f},
                                                 Ring {1.4f, 0.048f, 0.057f},
                                                 Ring {1.431f, 0.031f, 0.041f}};
        constexpr auto bareArm =
            std::array {Ring {0.9f, 0.026f, 0.032f, 0.f, 1.f},
                        Ring {1.033f, 0.036f, 0.042f, 0.002f, 1.f},
                        Ring {1.116f, 0.041f, 0.046f, 0.001f, 0.976f},
                        Ring {1.176f, 0.039f, 0.043f, -0.004f, 0.52f},
                        Ring {1.239f, 0.042f, 0.048f, 0.f, 0.026f},
                        Ring {1.33f, 0.041f, 0.046f, 0.f, 0.f}};
        constexpr auto hand = std::array {Ring {0.742f, 0.011f, 0.019f, 0.008f},
                                          Ring {0.775f, 0.018f, 0.032f, 0.006f},
                                          Ring {0.845f, 0.021f, 0.039f, 0.004f},
                                          Ring {0.93f, 0.022f, 0.025f, 0.f}};

        if (hasShortSleeves())
        {
            pieces.add(armPiece(limb, PersonPart::Skin, bareArm), bareArm);
            pieces.add(armPiece(limb, PersonPart::Top, shortSleeve), shortSleeve);
        }
        else
        {
            const auto thickness = outfit == Outfit::LongCoat     ? 1.12f
                                   : outfit == Outfit::GymClothes ? 0.92f
                                                                  : 1.f;
            pieces.add(armPiece(limb, PersonPart::Top, sleeve),
                       spanOf(resized(sleeve, thickness, thickness)));
        }

        const auto side = limb.sideOf(Bone::RightHand, outfit);
        pieces.add({.part = PersonPart::Skin,
                    .bones = Bones {limb.bone(Bone::RightHand)},
                    .sides = 8,
                    .sideAtFirst = side,
                    .sideAtLast = side},
                   hand);
    }

    void addExtras()
    {
        if (outfit == Outfit::Backpack)
            addBackpack();
        else if (outfit == Outfit::LongCoat)
            addScarf();
        else if (outfit == Outfit::Suit)
        {
            addShirtFront();
            addTie();
            addBriefcase();
        }
        else if (outfit == Outfit::JacketAndSkirt)
            addShirtFront();
        else if (outfit == Outfit::ToteBag || outfit == Outfit::CapAndBag)
            addShoppingBag();
    }

    struct Band
    {
        float height = 0.f;
        float halfWidth = 0.f;
        float aside = 0.f;
    };

    // Lies on the front of the torso.
    void addBand(PersonPart part, float thickness, std::span<const Band> bands)
    {
        // Shows through the simpler torso under it.
        constexpr auto thickerFarAway = 0.012f;
        const auto shownThickness = isClose ? thickness : thickness + thickerFarAway;
        auto rings = Rings {};

        for (const auto& band: bands)
        {
            const auto under = ringAt(spanOf(torso), band.height);
            const auto across = std::pow(std::abs(band.aside / under.halfWidth),
                                         2.f / torsoRoundness);
            const auto front =
                under.halfDepth
                * std::pow(std::max(0.f, 1.f - across), 0.5f * torsoRoundness);
            rings.add({.height = band.height,
                       .halfWidth = band.halfWidth,
                       .halfDepth = shownThickness,
                       .ahead = under.ahead + front,
                       .aside = band.aside});
        }

        pieces.add({.part = part, .bones = Bones {Bone::Chest}, .sides = 8},
                   spanOf(rings));
    }

    void addShirtFront()
    {
        constexpr auto front = std::array {Band {1.2f, 0.004f},
                                           Band {1.29f, 0.02f},
                                           Band {1.38f, 0.037f},
                                           Band {1.427f, 0.047f},
                                           Band {1.453f, 0.05f},
                                           Band {1.475f, 0.045f}};
        addBand(PersonPart::Shirt, 0.012f, front);
    }

    void addTie()
    {
        constexpr auto tie = std::array {Band {1.19f, 0.004f},
                                         Band {1.225f, 0.019f},
                                         Band {1.29f, 0.017f},
                                         Band {1.38f, 0.014f},
                                         Band {1.427f, 0.012f},
                                         Band {1.453f, 0.016f},
                                         Band {1.472f, 0.018f}};

        if (isClose)
            addBand(PersonPart::Accent, 0.019f, tie);
    }

    void addScarf()
    {
        constexpr auto loop = std::array {Ring {1.432f, 0.105f, 0.1f, 0.004f},
                                          Ring {1.462f, 0.122f, 0.117f, 0.009f},
                                          Ring {1.495f, 0.112f, 0.108f, 0.007f},
                                          Ring {1.522f, 0.082f, 0.076f, 0.003f}};
        constexpr auto end = std::array {Band {1.17f, 0.036f, -0.057f},
                                         Band {1.29f, 0.036f, -0.045f},
                                         Band {1.38f, 0.036f, -0.036f},
                                         Band {1.432f, 0.036f, -0.022f},
                                         Band {1.46f, 0.033f, 0.f}};

        pieces.add(
            {.part = PersonPart::Accent, .bones = Bones {Bone::Chest}, .sides = 12},
            loop);
        addBand(PersonPart::Accent, 0.02f, end);
    }

    void addBackpack()
    {
        constexpr auto boxy = 0.5f;
        constexpr auto pack = std::array {Ring {1.02f, 0.125f, 0.055f, -0.155f},
                                          Ring {1.05f, 0.145f, 0.075f, -0.17f},
                                          Ring {1.25f, 0.146f, 0.08f, -0.18f},
                                          Ring {1.38f, 0.13f, 0.066f, -0.16f},
                                          Ring {1.43f, 0.095f, 0.04f, -0.13f}};
        constexpr auto pocket = std::array {Ring {1.06f, 0.095f, 0.03f, -0.245f},
                                            Ring {1.2f, 0.095f, 0.03f, -0.25f},
                                            Ring {1.23f, 0.085f, 0.015f, -0.25f}};
        const auto chest = Bones {Bone::Chest};

        pieces.add({.part = PersonPart::Accent,
                    .bones = chest,
                    .sides = 12,
                    .roundness = boxy},
                   pack);

        if (isClose)
            pieces.add({.part = PersonPart::Accent,
                        .bones = chest,
                        .sides = 8,
                        .roundness = boxy},
                       pocket);

        for (auto side: {-1.f, 1.f})
            addStrap(side);
    }

    void addStrap(float side)
    {
        const auto front = std::array {Band {1.12f, 0.02f, 0.138f * side},
                                       Band {1.17f, 0.021f, 0.133f * side},
                                       Band {1.29f, 0.022f, 0.122f * side},
                                       Band {1.38f, 0.022f, 0.115f * side},
                                       Band {1.427f, 0.022f, 0.11f * side},
                                       Band {1.453f, 0.022f, 0.105f * side}};
        const auto overShoulder =
            std::array {Ring {1.44f, 0.022f, 0.075f, -0.035f, 0.f, 0.105f * side},
                        Ring {1.479f, 0.02f, 0.065f, -0.04f, 0.f, 0.1f * side}};

        addBand(PersonPart::Accent, 0.013f, front);
        pieces.add(
            {.part = PersonPart::Accent, .bones = Bones {Bone::Chest}, .sides = 8},
            overShoulder);
    }

    Piece bagPiece(const Limb& limb, PersonPart part, int sides) const
    {
        const auto side = limb.sideOf(Bone::RightBag, outfit);
        return {.part = part,
                .bones = Bones {limb.bone(Bone::RightBag)},
                .sides = sides,
                .sideAtFirst = side,
                .sideAtLast = side};
    }

    void addHandles(const Limb& limb, PersonPart part, float bagTop, float apart)
    {
        for (auto end: {-1.f, 1.f})
        {
            const auto handle =
                std::array {Ring {bagTop, 0.008f, 0.011f, 0.008f + end * apart},
                            Ring {0.77f, 0.008f, 0.011f, 0.008f + end * 0.05f},
                            Ring {0.81f, 0.008f, 0.014f, 0.008f + end * 0.014f}};
            pieces.add(bagPiece(limb, part, 4), handle);
        }
    }

    void addBriefcase()
    {
        constexpr auto isLeft = false;
        constexpr auto handlesApart = 0.075f;
        constexpr auto briefcase = std::array {Ring {0.364f, 0.047f, 0.182f, 0.008f},
                                               Ring {0.374f, 0.054f, 0.194f, 0.008f},
                                               Ring {0.645f, 0.054f, 0.194f, 0.008f},
                                               Ring {0.66f, 0.046f, 0.181f, 0.008f}};

        auto piece = bagPiece({isLeft}, PersonPart::Leather, 12);
        piece.roundness = 0.34f;
        pieces.add(piece, briefcase);
        addHandles({isLeft}, PersonPart::Leather, 0.65f, handlesApart);
    }

    void addShoppingBag()
    {
        constexpr auto isLeft = true;
        constexpr auto handlesApart = 0.09f;
        constexpr auto bag = std::array {Ring {0.338f, 0.055f, 0.135f, 0.008f},
                                         Ring {0.375f, 0.077f, 0.164f, 0.008f},
                                         Ring {0.535f, 0.073f, 0.168f, 0.008f},
                                         Ring {0.605f, 0.062f, 0.17f, 0.008f},
                                         Ring {0.68f, 0.036f, 0.178f, 0.008f}};

        auto piece = bagPiece({isLeft}, PersonPart::Bag, 12);
        piece.roundness = 0.48f;
        pieces.add(piece, bag);
        addHandles({isLeft}, PersonPart::Bag, 0.67f, handlesApart);
    }

    Outfit outfit;
    bool isClose;
    PersonPieces pieces;

    // Against the outfits with the usual shoulders.
    float buildWidth;

    Rings torso;
};
} // namespace

PersonBody makePersonBody(PersonBodyKind kind)
{
    return BodyBuilder {kind}.build();
}
} // namespace blendiny::Render
