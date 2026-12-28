#include "LibertyFigure.h"

#include <algorithm>

// The formulas and the sizes are from districts/liberty.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks
{
namespace LibertyHead
{
using namespace LibertySculpt;

// How far the features stand out of the skull, and their light.
struct Relief
{
    float forwards = 0.f;
    float light = 1.f;
};

void addEyelid(Relief& face, float lid, float eye)
{
    auto arch = std::max(0.f, 1.f - eye * eye);
    auto upper = lid - 0.118f * arch + 0.016f;
    auto lower = lid + 0.102f * arch - 0.004f;
    auto taper = bump(square(eye / 0.957f));
    auto fold = bump((upper - 0.034f) / 0.045f) * taper;
    auto under = bump((lower + 0.033f) / 0.063f) * taper;

    face.forwards +=
        0.184f * arch * bump(lid / 0.165f) + 0.052f * fold + 0.077f * under;
    face.light += 0.111f * fold + 0.215f * under
                  - 0.179f * taper * bump((upper + 0.02f) / 0.047f)
                  - 0.103f * bump((lower + 0.11f) / 0.049f) * taper;
}

void addNose(Relief& face, float u, float y)
{
    auto h = (y - 29.69f) / 1.37f;
    auto width =
        0.151f + 0.026f * bump((h - 0.08f) * 5.f) + 0.102f * bump((h - 1.08f) * 4.f);
    auto wing = bump((u - 0.254f) / 0.124f) * bump((y - 29.813f) / 0.11f);
    auto nostril = bump((u - 0.228f) / 0.081f) * bump((y - 29.743f) / 0.049f);
    auto bridge =
        0.148f * bump((h - 0.51f) / 0.49f) + 0.299f * bump((h - 0.229f) / 0.649f);
    auto tip = bump((y - 29.751f - u * 0.212f) / 0.101f) * bump(u / 0.165f);
    auto slope = std::clamp((y - 29.605f - 0.366f * u) / 0.182f, 0.f, 1.f);

    face.forwards += slope
                         * (bridge * bump(std::pow(u / width, 1.15f))
                            + 0.071f * bump(u / 0.287f) * bump((h - 0.32f) / 0.57f))
                     + 0.134f * tip + 0.187f * wing - 0.063f * nostril;
    face.light +=
        0.078f * tip - 0.74f * nostril
        - 0.17f * bump((y - 29.713f - u * 0.116f) / 0.051f) * bump(u / 0.316f);
}

float lipLineAt(float u)
{
    return 29.331f + 0.017f * bump((u - 0.159f) / 0.108f)
           + 0.016f * bump((u - 0.342f) / 0.092f);
}

void addMouth(Relief& face, float u, float y)
{
    auto smile = bump((u - 0.392f - 0.397f * (29.757f - y)) / 0.079f)
                 * bump((y - 29.562f) / 0.284f);
    auto aboveLip = bump((u - 0.093f) / 0.052f) * bump((y - 29.596f) / 0.103f);
    auto l = y - lipLineAt(u);
    auto t = std::min(1.f, u / 0.519f);
    auto full = 1.f - t * t * t * t;
    auto narrow = 1.f - t * t;
    auto crest = 0.073f + 0.051f * bump((u - 0.169f) / 0.097f);
    auto top = bump((l - crest * 0.63f) / 0.081f) * full;
    auto bottom = bump((l + 0.062f) / 0.077f) * narrow;
    auto gap = bump(l / 0.024f) * full;
    auto under = bump((l + 0.168f) / 0.052f) * narrow;

    face.forwards += 0.13f * top + 0.141f * bottom - 0.028f * gap - 0.03f * under
                     - 0.026f * smile + 0.037f * aboveLip
                     + 0.037f * bump((y - 29.328f) / 0.314f) * bump(u / 0.532f);
    face.light += 0.027f * top + 0.111f * bottom - 0.561f * gap - 0.221f * under
                  - 0.108f * smile;
}

Relief reliefAt(float x, float y)
{
    auto side = x < 0.f ? -1.f : 1.f;
    auto u = std::abs(x);
    auto eye = (u - 0.681f) / 0.396f;
    auto lid = y - 30.573f - eye * 0.028f + 0.008f * side;

    auto socket = bump((u - 0.683f) / 0.46f) * bump((lid - 0.048f) / 0.239f);
    auto hollow = bump((u - 0.667f) / 0.516f) * bump((lid - 0.153f) / 0.187f);
    auto brow = bump((u - 0.647f) / 0.605f)
                * bump((y - 31.002f - 0.049f * eye + 0.107f * eye * eye) / 0.171f);
    auto cheek = bump((u - 0.932f) / 0.517f) * bump((y - 30.159f) / 0.327f);
    auto underCheek = bump((u - 0.887f) / 0.32f) * bump((y - 29.622f) / 0.406f);
    auto jaw = bump((u - 0.831f) / 0.28f) * bump((y - 29.111f) / 0.284f);
    auto chin = bump((y - 28.852f) / 0.26f) * bump(u / 0.58f);

    auto face =
        Relief {0.138f * brow - 0.192f * socket - 0.11f * hollow + 0.112f * cheek
                    - 0.042f * underCheek + 0.049f * jaw + 0.193f * chin,
                1.f - 0.472f * socket - 0.207f * hollow + 0.053f * cheek
                    + 0.059f * brow - 0.071f * underCheek};

    if (y > 30.094f && y < 31.129f && u > 0.154f && u < 1.31f)
        addEyelid(face, lid, eye);

    if (u < 0.94f && y < 31.76f)
    {
        addNose(face, u, y);
        addMouth(face, u, y);
    }

    face.light = std::max(0.177f, face.light);
    return face;
}

void addFace(Sculptor& head)
{
    // The height, the half width and depth, and the middle.
    static const auto skull = Table<4> {{28.58f, 0.269f, 0.512f, 0.804f},
                                        {28.69f, 0.759f, 1.194f, 0.434f},
                                        {28.88f, 1.073f, 1.457f, 0.144f},
                                        {29.11f, 1.165f, 1.536f, 0.051f},
                                        {29.32f, 1.209f, 1.579f, 0.063f},
                                        {29.51f, 1.263f, 1.579f, 0.083f},
                                        {29.69f, 1.317f, 1.626f, 0.048f},
                                        {29.83f, 1.354f, 1.637f, 0.041f},
                                        {30.08f, 1.416f, 1.661f, 0.021f},
                                        {30.43f, 1.478f, 1.692f, -0.025f},
                                        {30.61f, 1.499f, 1.725f, -0.06f},
                                        {30.81f, 1.526f, 1.74f, -0.062f},
                                        {31.037f, 1.528f, 1.751f, -0.046f},
                                        {31.282f, 1.524f, 1.759f, -0.061f},
                                        {31.69f, 1.571f, 1.678f, -0.094f},
                                        {32.196f, 1.569f, 1.577f, -0.154f},
                                        {32.877f, 1.356f, 1.361f, -0.22f},
                                        {33.632f, 0.682f, 0.815f, -0.48f},
                                        {33.86f, 0.032f, 0.04f, -0.493f}};

    constexpr auto sides = 48;
    constexpr auto faceSteps = 14.f;
    constexpr auto faceRows = 56;
    constexpr auto rowsAbove = 8;
    constexpr auto rows = faceRows + rowsAbove;

    head.addSkin(
        sides,
        rows,
        [](float share, float around)
        {
            constexpr auto squareness = 0.622f;

            auto row = share * rows;
            auto stepsAbove = (float) (skull.size() - 1) - faceSteps;
            auto step = row < faceRows
                            ? row * faceSteps / faceRows
                            : faceSteps + (row - faceRows) * stepsAbove / rowsAbove;
            auto [y, halfWidth, halfDepth, middle] =
                alongTable(skull, step / (float) (skull.size() - 1));

            // Closer together on the face than behind it.
            auto fromFront = around < 0.5f ? around : around - 1.f;
            auto turn = fullTurn * fromFront
                        * (0.453f + 0.547f * square(square(2.f * fromFront)));
            auto x = halfWidth * std::sin(turn);
            auto cosine = std::cos(turn);
            auto [forwards, light] =
                cosine > 0.f ? reliefAt(x, y) : Relief {0.f, 0.79f};
            auto z = halfDepth
                     * std::copysign(std::pow(std::abs(cosine), squareness), cosine);

            return SkinPoint {{x, y, middle + z + forwards * cosine}, light};
        });
}

// The edges of the lids, and the dark gap under the upper one. The side is -1 or 1.
void addLids(Sculptor& head, float side)
{
    constexpr auto steps = 16;

    auto upper = Tube {.sides = 6, .rows = steps, .light = 0.938f};
    auto gap = Tube {.sides = 5, .rows = steps, .light = 0.261f};
    auto lower = Tube {.sides = 6, .rows = steps, .light = 1.028f};

    for (auto step = 0; step <= steps; ++step)
    {
        auto eye = 2.f * (float) step / steps - 1.f;
        auto arch = 1.f - eye * eye;
        auto line = eye * 0.028f - 0.008f * side;

        auto x = 0.681f + 0.396f * eye;
        auto y = 30.581f + line + 0.118f * arch;
        auto z =
            1.666f - 0.529f * x * x / 2.25f
            + reliefAt(side * x, y).forwards * std::sqrt(1.f - square(x / 1.509f));

        upper.path.add({side * x, y, z + 0.004f, 0.009f + 0.02f * arch, 0.027f});
        gap.path.add({side * x, y - 0.014f, z - 0.005f, 0.013f, 0.023f});

        x = 0.681f + 0.393f * eye;
        y = 30.562f + line - 0.119f * arch;
        auto roundness = 1.f - square(x / 1.49f);
        z = 1.706f * std::pow(roundness, 0.311f) - 0.054f
            + reliefAt(side * x, y).forwards * std::sqrt(roundness);

        lower.path.add({side * x, y, z, 0.013f + 0.023f * arch, 0.037f});
    }

    for (auto& tube: {upper, gap, lower})
        head.addTube(tube);
}

void addLipLine(Sculptor& head)
{
    constexpr auto steps = 28;
    auto line = Tube {.rows = 26, .light = 0.347f};

    for (auto step = 0; step <= steps; ++step)
    {
        auto x = 0.033f * (float) (step - steps / 2);
        auto y = lipLineAt(std::abs(x));
        auto z = 1.651f - 0.329f * x * x
                 + reliefAt(x, y).forwards * std::sqrt(1.f - square(x / 1.205f));

        line.path.add({x, y, z, 0.008f, 0.023f});
    }

    head.addTube(line);
}

void addEar(Sculptor& head, float side)
{
    constexpr auto steps = 14;
    auto rim = Tube {.rows = steps, .guide = {1.f, 0.f, 0.f}};

    for (auto step = 0; step <= steps; ++step)
    {
        auto turn = fullTurn * (float) step / steps;
        auto cosine = std::cos(turn);
        rim.path.add(roundAt(side * (1.662f + 0.044f * cosine),
                             30.095f + 0.402f * cosine,
                             -0.163f + 0.222f * std::sin(turn) + 0.04f * cosine,
                             0.071f));
    }

    head.addBall({1.496f * side, 30.065f, -0.133f}, {0.204f, 0.511f, 0.277f});
    head.addTube(rim);
}

// Parted in the middle, over the ear to the back. The side is -1 or 1.
void addWaves(Sculptor& head, float side)
{
    auto path = Table<5> {{0.001f, 31.993f, 1.489f, 0.286f, 0.311f},
                          {0.298f, 31.886f, 1.553f, 0.339f, 0.369f},
                          {0.836f, 31.721f, 1.394f, 0.492f, 0.395f},
                          {1.36f, 31.51f, 0.996f, 0.477f, 0.387f},
                          {1.619f, 31.266f, 0.457f, 0.396f, 0.361f},
                          {1.695f, 31.013f, -0.084f, 0.397f, 0.405f},
                          {1.665f, 30.738f, -0.551f, 0.449f, 0.38f},
                          {1.327f, 30.527f, -1.385f, 0.383f, 0.341f},
                          {0.63f, 30.478f, -2.306f, 0.431f, 0.326f}};

    for (auto& point: path)
        point[0] *= side;

    head.addSkin(
        12,
        64,
        [&](float share, float around)
        {
            constexpr auto nearby = 0.001f;
            constexpr auto numFlutes = 16.4f;

            auto [x, y, z, halfWidth, halfHeight] = alongTable(path, share);
            auto before = alongTable(path, share - nearby);
            auto after = alongTable(path, share + nearby);
            auto along = eacp::Maths::normalize(
                Vec3 {after[0] - before[0], 0.f, after[2] - before[2]});

            // Both sides are wound to face outwards.
            auto turn = -side * fullTurn * around;
            auto flute = share * numFlutes
                         - 0.28f * std::sin(2.f * turn + 5.f * share)
                         + 0.48f * std::sin(3.f * share);
            auto crest = std::cos(fullTurn * flute);
            auto swelling = crest * 0.026f;
            auto pinch = std::min(1.f, 0.923f + 0.077f * share / 0.14f);
            auto outwards = (halfWidth + swelling) * std::cos(turn) * pinch * side;
            auto wave =
                std::sin(turn) * (0.038f + 0.062f * bump((share - 0.17f) / 0.31f));

            return SkinPoint {{x - along.z * outwards + along.x * wave,
                               y + (halfHeight + swelling) * std::sin(turn),
                               z + along.x * outwards + along.z * wave},
                              0.91f + 0.129f * crest + 0.116f * std::sin(turn)};
        });
}

// From under the bun down to the shoulders.
void addLocks(Sculptor& head, float side)
{
    for (auto index = 0; index < 4; ++index)
    {
        auto step = (float) index;

        head.addTube(
            {.path = {roundAt(side * (0.69f + step * 0.17f), 31.29f, -1.51f, 0.152f),
                      roundAt(side * (0.82f + step * 0.16f), 30.4f, -1.92f, 0.212f),
                      roundAt(side * (0.91f + step * 0.137f), 29.75f, -1.73f, 0.26f),
                      roundAt(side * (1.37f + step * 0.173f),
                              28.24f,
                              -1.67f + step * 0.204f,
                              0.198f),
                      roundAt(side * (1.49f + step * 0.22f), 27.39f, -1.21f, 0.201f),
                      roundAt(side * 2.23f, 26.63f, -0.73f, 0.08f)},
             .sides = 6,
             .rows = 12,
             .light = 0.7f + step * 0.047f});
    }
}

void addHair(Sculptor& head)
{
    head.addBall({0.f, 30.38f, -1.96f}, {1.27f, 1.21f, 1.16f});

    for (auto side: {-1.f, 1.f})
    {
        addWaves(head, side);
        addLocks(head, side);

        head.addTube({.path = {roundAt(side * 0.78f, 30.8f, -1.96f, 0.39f),
                               roundAt(side * 1.44f, 29.9f, -1.85f, 0.458f),
                               roundAt(side * 1.74f, 29.49f, -1.19f, 0.38f),
                               roundAt(side * 1.82f, 28.36f, -1.33f, 0.337f),
                               roundAt(side * 2.16f, 27.51f, -0.83f, 0.3f),
                               roundAt(side * 2.49f, 27.17f, -0.66f, 0.06f)},
                      .sides = 12,
                      .rows = 15,
                      .light = 0.83f,
                      .grooves = 5});
    }
}
} // namespace LibertyHead

void addLibertyHead(Landmark& landmark)
{
    auto head = LibertySculpt::Sculptor {landmark.solids, LibertyFigure::head};
    LibertyHead::addFace(head);
    LibertyHead::addLipLine(head);

    for (auto side: {-1.f, 1.f})
    {
        LibertyHead::addLids(head, side);
        LibertyHead::addEar(head, side);
    }

    LibertyHead::addHair(head);
}
} // namespace blendiny::Landmarks
