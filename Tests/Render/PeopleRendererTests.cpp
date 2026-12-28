#include "PeopleScene.h"

using namespace nano;

namespace PeopleRendererTests
{
using namespace RenderTests;
using namespace blendiny::Render;
using namespace blendiny::Pedestrians;
using eacp::Vector;

namespace
{
constexpr auto pictureSize = 256;
constexpr auto pictureMiddle = pictureSize / 2;

std::function<void()> withPeople(void (*body)(PeopleScene&))
{
    return [body]
    {
        if (!eacp::GPU::Device::shared().isValid())
        {
            std::puts("SKIPPED: no GPU");
            return;
        }

        for (auto samples: {1, 4})
        {
            auto scene =
                PeopleScene {samples, (float) pictureSize, (float) pictureSize};
            body(scene);
        }
    };
}

float brightnessOf(const Color& pixel)
{
    return pixel.r + pixel.g + pixel.b;
}

float brightnessOf(const Vec3& colour)
{
    return colour.x + colour.y + colour.z;
}

PedestrianAppearance palePersonWithDarkHair()
{
    for (auto seed = 1u;; ++seed)
    {
        const auto person = personAt({}, seed);
        const auto colours = PersonShape::from(person.id).colours;

        if (brightnessOf(colours[PersonPart::Skin]) > 1.f
            && brightnessOf(colours[PersonPart::Hair]) < 0.1f)
            return person;
    }
}

// The size of the person's image, against a picture without them.
int pixelsShowing(PeopleScene& scene, const PedestrianAppearance& person)
{
    scene.setPeople({});
    const auto empty = scene.imageNow();
    scene.setPeople({person});
    const auto image = scene.imageNow();
    auto count = 0;

    for (auto y = 0; y < pictureSize; ++y)
        for (auto x = 0; x < pictureSize; ++x)
            if (!eacp::Testing::isNearColor(image.at(x, y), empty.at(x, y), 0.02f))
                ++count;

    return count;
}
} // namespace

auto tPeopleFace = test("PeopleRenderer/aPersonFacesTheirHeading") = withPeople(
    [](PeopleScene& scene)
    {
        constexpr auto numHeadings = 8;
        auto person = palePersonWithDarkHair();
        person.isWaiting = true;
        const auto faceHeight = 1.64f * PersonShape::from(person.id).scale * upwards;

        for (auto step = 0; step < numHeadings; ++step)
        {
            person.heading =
                2.f * std::numbers::pi_v<float> * (float) step / numHeadings;
            const auto forward =
                Vec3 {std::sin(person.heading), 0.f, std::cos(person.heading)};

            auto headFrom = [&](const Vec3& direction)
            {
                constexpr auto narrow = 0.06f;
                scene.look(faceHeight + direction * 5.f, faceHeight, narrow);
                scene.setPeople({person});
                return brightnessOf(
                    scene.imageNow().at(pictureMiddle, pictureMiddle));
            };

            check(headFrom(forward) > 1.3f * headFrom(forward * -1.f));
        }
    });

auto tPeopleHeight = test("PeopleRenderer/aPersonStandsOnTheGroundAtTheirHeight") =
    withPeople(
        [](PeopleScene& scene)
        {
            constexpr auto distance = 20.f;
            constexpr auto visibleHeight = 4.f;
            constexpr auto pixelsPerMetre = pictureSize / visibleHeight;

            scene.hasGround = false;
            scene.hasShadows = false;
            const auto ground = 30.f;
            const auto centre = Vec3 {0.f, ground + 1.f, 0.f};
            scene.look(centre + south * distance,
                       centre,
                       2.f * std::atan(0.5f * visibleHeight / distance));

            auto person = personAt({0.f, ground, 0.f});
            person.isWaiting = true;
            scene.setPeople({});
            const auto empty = scene.imageNow();
            scene.setPeople({person});
            const auto image = scene.imageNow();
            auto top = pictureSize;
            auto bottom = 0;

            for (auto y = 0; y < pictureSize; ++y)
                for (auto x = 0; x < pictureSize; ++x)
                    if (!eacp::Testing::isNearColor(
                            image.at(x, y), empty.at(x, y), 0.02f))
                    {
                        top = std::min(top, y);
                        bottom = std::max(bottom, y + 1);
                    }

            const auto footAt = pictureMiddle + pixelsPerMetre;
            const auto tall = 1.791f * PersonShape::from(person.id).scale;
            check(std::abs((float) bottom - footAt) <= 3.f);
            check(std::abs((float) (bottom - top) - tall * pixelsPerMetre) <= 4.f);
        });

auto tPeopleFade = test("PeopleRenderer/dissolveByTheirShownShare") = withPeople(
    [](PeopleScene& scene)
    {
        scene.hasShadows = false;
        scene.look({0.f, 1.f, 3.f}, {0.f, 0.9f, 0.f});
        auto person = personAt({});

        const auto whole = pixelsShowing(scene, person);
        person.opacity = 0.5f;
        const auto half = pixelsShowing(scene, person);
        person.opacity = 0.f;

        check(whole > 2000);
        check(half > 0.4f * (float) whole);

        // With samples, a pixel shows when any of its share does.
        check(half < 0.7f * (float) whole);
        check(pixelsShowing(scene, person) == 0);
        check(scene.people.lastDrawn().drawCalls == 0);
    });

auto tPeopleCalls = test("PeopleRenderer/twoHundredTakeOneDrawCallABodyInAPass") =
    withPeople(
        [](PeopleScene& scene)
        {
            constexpr auto wideEnough = 1.f;
            scene.look({0.f, 1.6f, 0.f}, {0.f, 1.2f, -10.f}, wideEnough);
            scene.setPeople({});
            scene.imageNow();

            auto callsWithout = Vector<int> {};

            for (auto index = 0; index < scene.caster.cascadeCount(); ++index)
                callsWithout.add(scene.caster.lastDrawn(index).meshes);

            scene.setPeople(crowdOf200());
            scene.imageNow();
            check(scene.people.lastDrawn().people == 200);
            check(scene.people.lastDrawn().drawCalls <= numPersonBodies);
            check(scene.caster.lastDrawn(0).meshes > callsWithout[0]);

            for (auto index = 0; index < scene.caster.cascadeCount(); ++index)
                check(scene.caster.lastDrawn(index).meshes
                      <= callsWithout[index] + numPersonBodies);
        });

auto tPeopleCulled = test("PeopleRenderer/thoseOutOfViewAreNotSent") = withPeople(
    [](PeopleScene& scene)
    {
        scene.look({0.f, 1.6f, 0.f}, {0.f, 1.6f, -10.f});
        scene.setPeople({personAt({0.f, 0.f, 5.f}, 1),
                         personAt({0.f, 0.f, -5.f}, 2),
                         personAt({0.f, 0.f, -personFadeEnd - 1.f}, 3)});
        scene.imageNow();
        check(scene.people.lastDrawn().people == 1);
    });

auto tPeopleStay = test("PeopleRenderer/stayUntilReplaced") = withPeople(
    [](PeopleScene& scene)
    {
        constexpr auto moreFramesThanAreInFlight = 6;
        scene.look({0.f, 1.f, 4.f}, {0.f, 0.9f, 0.f});
        scene.setPeople({personAt({})});
        const auto first = scene.imageNow();

        for (auto frame = 0; frame < moreFramesThanAreInFlight; ++frame)
        {
            const auto later = scene.imageNow();

            for (auto y = 0; y < pictureSize; y += 8)
                check(eacp::Testing::isNearColor(
                    later.at(pictureMiddle, y), first.at(pictureMiddle, y), 0.f));
        }
    });

auto tPeopleShadow = test("PeopleRenderer/castAShadowAwayFromTheSun") = withPeople(
    [](PeopleScene& scene)
    {
        const auto towardsSun = lightAt({}, 0.f).towardsSun;
        const auto awayFromSun = normalize(Vec3 {-towardsSun.x, 0.f, -towardsSun.z});
        const auto chestShadow = awayFromSun * 0.95f;

        auto brightnessAt = [&](const Vec3& place, float eyeHeight)
        {
            constexpr auto narrow = 0.1f;
            scene.look(place + upwards * eyeHeight, place, narrow, north);
            return brightnessOf(scene.imageNow().at(pictureMiddle, pictureMiddle));
        };

        auto person = personAt({});
        person.heading = std::atan2(awayFromSun.x, awayFromSun.z);

        constexpr auto eyeHeight = 8.f;
        scene.look(upwards * eyeHeight, {}, 0.1f, north);
        scene.setPeople({person});
        const auto open = brightnessAt(chestShadow * -1.f, eyeHeight);
        check(brightnessAt(chestShadow, eyeHeight) < 0.6f * open);
        check(brightnessAt(awayFromSun * 2.2f, eyeHeight) > 0.99f * open);

        person.opacity = 0.f;
        scene.setPeople({person});
        check(brightnessAt(chestShadow, eyeHeight) > 0.99f * open);
    });
} // namespace PeopleRendererTests
