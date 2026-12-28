#include <blendiny/Shapes/LeafMask.h>
#include <blendiny/Shapes/LeafyTrees.h>

#include <eacp/Core/Maths/Constants.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>

using namespace nano;

namespace TreeLevelTests
{
using namespace blendiny;
using eacp::Maths::Vec3;
using World::CrownForm;

struct NamedForm
{
    CrownForm form;
    const char* name;
};

constexpr auto forms = std::array {NamedForm {CrownForm::OpenFan, "open fan"},
                                   NamedForm {CrownForm::Ordinary, "ordinary"},
                                   NamedForm {CrownForm::Upright, "upright"},
                                   NamedForm {CrownForm::Broad, "broad"}};

constexpr auto leafColour = Vec3 {0.148f, 0.196f, 0.052f};
constexpr auto barkColour = Vec3 {0.099f, 0.083f, 0.064f};

// As high as the city's. `turn` is in radians, and stands for the tree's yaw.
Vec3 sunDirection(float turn)
{
    return normalize(Vec3 {0.928f * std::cos(turn), 1.18f, 0.928f * std::sin(turn)});
}

// Close to the city's light: a sun and a hemisphere of sky.
Vec3 lightOn(const Vec3& normal, const Vec3& towardsSun)
{
    auto sun = Vec3 {4.39f, 3.79f, 3.14f};
    auto sky = Vec3 {0.59f, 0.78f, 1.09f};
    auto ground = Vec3 {0.84f, 0.65f, 0.47f};

    auto upwards = 0.5f + 0.5f * normal.y;
    return sun * std::max(dot(normal, towardsSun), 0.f) + sky * upwards
           + ground * (1.f - upwards);
}

// What TreeShader lets through a leaf from behind, tinted.
Vec3 lightThrough(const Vec3& normal, const Vec3& towardsSun)
{
    auto sun = Vec3 {4.39f, 3.79f, 3.14f};
    auto sky = Vec3 {0.59f, 0.78f, 1.09f};
    auto shareAndTint = Vec3 {1.12f, 1.2f, 0.55f} * 0.36f;

    return shareAndTint
           * (sun * std::max(-dot(normal, towardsSun), 0.f)
              + sky * (0.5f - 0.5f * normal.y));
}

struct Picture
{
    static constexpr auto size = 128;
    static constexpr auto widthInMetres = 12.f;
    static constexpr auto nothing = -std::numeric_limits<float>::max();

    Picture()
    {
        nearness.fill(nothing);
        colours.fill({});
    }

    int covered() const
    {
        return (int) std::ranges::count_if(
            nearness, [](float value) { return value != nothing; });
    }

    Vec3 meanColour() const
    {
        auto sum = Vec3 {};

        for (auto& colour: colours)
            sum = sum + colour;

        return sum / (float) covered();
    }

    std::array<float, size * size> nearness;
    std::array<Vec3, size * size> colours;
};

struct Projected
{
    Vec3 pixel;
    Vec3 normal;
    Vec3 albedo;
    Vec3 seenThrough;
    eacp::Maths::Vec2 place;
};

// Without `leaves`, triangles are solid and seen from the front only.
void fill(Picture& picture,
          const std::array<Projected, 3>& corners,
          const Vec3& towardsSun,
          const Shapes::LeafMaskLevel* leaves)
{
    auto& [a, b, c] = corners;

    auto doubledArea = [](const Vec3& p, const Vec3& q, const Vec3& r)
    { return (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x); };

    auto whole = doubledArea(a.pixel, b.pixel, c.pixel);

    if (whole == 0.f || (whole < 0.f && leaves == nullptr))
        return;

    auto texelAt = [&](const eacp::Maths::Vec2& place)
    {
        auto texelOf = [&](float share)
        { return std::min((int) (share * (float) leaves->size), leaves->size - 1); };

        return leaves->at(texelOf(place.x), texelOf(place.y));
    };

    auto lowest = min(a.pixel, min(b.pixel, c.pixel));
    auto highest = max(a.pixel, max(b.pixel, c.pixel));

    for (auto y = (int) lowest.y; y <= (int) highest.y; ++y)
        for (auto x = (int) lowest.x; x <= (int) highest.x; ++x)
        {
            auto centre = Vec3 {(float) x + 0.5f, (float) y + 0.5f, 0.f};
            auto forA = doubledArea(b.pixel, c.pixel, centre) / whole;
            auto forB = doubledArea(c.pixel, a.pixel, centre) / whole;
            auto forC = 1.f - forA - forB;

            if (forA < 0.f || forB < 0.f || forC < 0.f)
                continue;

            auto nearness = forA * a.pixel.z + forB * b.pixel.z + forC * c.pixel.z;
            auto index = (std::size_t) (y * Picture::size + x);

            if (nearness <= picture.nearness[index])
                continue;

            auto normal =
                normalize(a.normal * forA + b.normal * forB + c.normal * forC);
            auto albedo = a.albedo * forA + b.albedo * forB + c.albedo * forC;
            auto seenThrough =
                a.seenThrough * forA + b.seenThrough * forB + c.seenThrough * forC;
            auto leafTone = 1.f;

            if (leaves != nullptr)
            {
                auto [coverage, tone] =
                    texelAt(a.place * forA + b.place * forB + c.place * forC);

                if (coverage < 128)
                    continue;

                leafTone = (float) tone / 128.f;
            }

            picture.nearness[index] = nearness;
            picture.colours[index] =
                (albedo * lightOn(normal, towardsSun)
                 + seenThrough * lightThrough(normal, towardsSun))
                * leafTone;
        }
}

// Without perspective, as a distant tree looks.
Picture pictureOf(const Shapes::TreeMesh& mesh,
                  const Vec3& towardsEye,
                  const Vec3& towardsSun,
                  const Shapes::LeafMaskLevel* leaves)
{
    constexpr auto middleOfTree = Vec3 {0.f, 4.2f, 0.f};
    constexpr auto pixelsPerMetre = (float) Picture::size / Picture::widthInMetres;

    auto isFromAbove = towardsEye.y > 0.99f;
    auto roughlyUp = isFromAbove ? Vec3 {0.f, 0.f, -1.f} : Vec3 {0.f, 1.f, 0.f};
    auto right = normalize(cross(roughlyUp, towardsEye));
    auto up = cross(towardsEye, right);

    auto projected = [&](std::uint32_t index)
    {
        auto& vertex = mesh.vertices[(int) index];
        auto fromMiddle = vertex.position - middleOfTree;
        auto isLeaf = vertex.part == Shapes::TreePart::Leaf;
        constexpr auto half = 0.5f * (float) Picture::size;

        return Projected {{dot(fromMiddle, right) * pixelsPerMetre + half,
                           dot(fromMiddle, up) * pixelsPerMetre + half,
                           dot(fromMiddle, towardsEye)},
                          vertex.normal,
                          (isLeaf ? leafColour : barkColour) * vertex.shade,
                          isLeaf ? leafColour * std::lerp(vertex.shade, 1.f, 0.4f)
                                 : Vec3 {},
                          vertex.place};
    };

    auto picture = Picture {};

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto part = mesh.vertices[(int) mesh.indices[first]].part;
        fill(picture,
             {projected(mesh.indices[first]),
              projected(mesh.indices[first + 1]),
              projected(mesh.indices[first + 2])},
             towardsSun,
             part == Shapes::TreePart::Leaf ? leaves : nullptr);
    }

    return picture;
}

struct Look
{
    float area = 0.f;
    Vec3 colour;
};

// Averaged around the tree.
Look lookOf(const Shapes::TreeMesh& mesh,
            float degreesAboveHorizon,
            const Shapes::LeafMaskLevel* leaves = nullptr)
{
    constexpr auto numDirections = 8;

    auto look = Look {};
    auto elevation = degreesAboveHorizon * eacp::Maths::twoPi / 360.f;

    for (auto step = 0; step < numDirections; ++step)
    {
        auto around = eacp::Maths::twoPi * (float) step / (float) numDirections;
        auto towardsEye = Vec3 {std::cos(around) * std::cos(elevation),
                                std::sin(elevation),
                                std::sin(around) * std::cos(elevation)};

        for (auto turn: {0.f, 1.6f, 3.1f, 4.7f})
        {
            auto picture = pictureOf(mesh, towardsEye, sunDirection(turn), leaves);
            look.area += (float) picture.covered();
            look.colour = look.colour + picture.meanColour();
        }
    }

    return look;
}

Look over(const Look& look, const Look& reference)
{
    return {look.area / reference.area, look.colour / reference.colour};
}

void print(const char* name, float degrees, const Look& look)
{
    std::printf("%s from %.0f degrees: area %.3f, colour %.3f %.3f %.3f\n",
                name,
                degrees,
                look.area,
                look.colour.x,
                look.colour.y,
                look.colour.z);
}

bool isWithin(float ratio, float tolerance)
{
    return std::abs(ratio - 1.f) <= tolerance;
}

auto tTreeLevels = test("TreeLevels/bothLevelsCoverAndColourTheSame") = []
{
    constexpr auto areaTolerance = 0.03f;
    constexpr auto colourTolerance = 0.03f;

    for (auto& [form, name]: forms)
        for (auto degrees: {0.f, 20.f, 45.f, 90.f})
        {
            auto look = over(lookOf(Shapes::farTreeTemplateOf(form), degrees),
                             lookOf(Shapes::treeTemplateOf(form), degrees));
            auto& [area, colour] = look;
            print(name, degrees, look);

            check(isWithin(area, areaTolerance));
            check(isWithin(colour.x, colourTolerance));
            check(isWithin(colour.y, colourTolerance));
            check(isWithin(colour.z, colourTolerance));
        }
};

auto tLeafyLevel = test("TreeLevels/leafCardsCoverAndColourAsTheNearLevelDoes") = []
{
    constexpr auto areaTolerance = 0.08f;
    constexpr auto colourTolerance = 0.1f;

    // As fine as the pixels of a Picture.
    constexpr auto levelOfSixteenTexels = 4;

    for (auto& [form, name]: forms)
    {
        auto mask = Shapes::leafMaskOf(form);
        auto& leaves = mask.levels[levelOfSixteenTexels];

        for (auto degrees: {0.f, 20.f, 45.f})
        {
            auto look =
                over(lookOf(Shapes::leafyTreeTemplateOf(form), degrees, &leaves),
                     lookOf(Shapes::treeTemplateOf(form), degrees));
            auto& [area, colour] = look;
            print(name, degrees, look);

            check(isWithin(area, areaTolerance));
            check(isWithin(colour.x, colourTolerance));
            check(isWithin(colour.y, colourTolerance));
            check(isWithin(colour.z, colourTolerance));
        }
    }
};
} // namespace TreeLevelTests
