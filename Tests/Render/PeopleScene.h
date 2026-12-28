#pragma once

#include "Offscreen.h"

#include <blendiny/Pedestrians/PersonHash.h>
#include <blendiny/Render/PeopleRenderer.h>

namespace RenderTests
{
using blendiny::Pedestrians::PedestrianAppearance;

// People on a flat grey pavement in the open, as large as asked for.
struct PeopleScene final : eacp::GPU::GPUView
{
    PeopleScene(int samples, float width, float height)
        : ground(samples)
        , people(samples)
        , scene(samples)
        , aspectRatio(width / height)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, width, height});

        auto light = mattDaylight();
        light.fogDensity = 0.f;
        ground.setLight(light);
        people.setLight(light);

        constexpr auto halfWidth = 500.f;
        ground.add(
            boxAt(downwards * halfWidth, halfWidth, Color::fromRGB(0xbcbcbc)));
        caster.addSource(people);
    }

    void look(const Vec3& eye,
              const Vec3& target,
              float verticalFov = std::numbers::pi_v<float> / 4.f,
              const Vec3& up = upwards)
    {
        camera.eye = eye;
        camera.view = Mat4::lookAt(eye, target, up);
        camera.verticalFov = verticalFov;
    }

    void setPeople(const eacp::Vector<PedestrianAppearance>& newPeople)
    {
        people.setPeople({newPeople.data(), (std::size_t) newPeople.size()},
                         camera.eye);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        if (hasShadows)
        {
            caster.draw(frame,
                        {.meshes = ground.shadowCasters(), .walls = {}},
                        camera,
                        aspectRatio,
                        blendiny::Render::lightAt({}, 0.f).towardsSun);
            ground.setShadow(caster);
            people.setShadow(caster);
        }

        {
            constexpr auto nearDistance = 0.09f;
            constexpr auto paleSky = Vec3 {0.35f, 0.5f, 0.75f};
            const auto viewProjection =
                Mat4::perspectiveReversedZ(
                    aspectRatio, camera.verticalFov, nearDistance)
                * camera.view;

            auto pass = scene.beginPass(frame, paleSky);

            if (hasGround)
                ground.draw(pass, viewProjection);

            people.draw(pass, viewProjection);
        }

        scene.present(frame);
    }

    Image imageNow()
    {
        auto image = renderToImage(1.f);
        nano::check(image.isValid());
        return image;
    }

    blendiny::Render::ShadowCaster caster;
    MeshRenderer ground;
    blendiny::Render::PeopleRenderer people;
    SceneTarget scene;
    EACPModels::SceneCamera camera;
    float aspectRatio;
    bool hasShadows = true;
    bool hasGround = true;
};

// The gait with both feet on the ground, far apart.
constexpr auto midStride = 0.04f;

inline PedestrianAppearance personAt(const Vec3& place, std::uint32_t seed = 1)
{
    auto person = PedestrianAppearance {};
    person.id = blendiny::Pedestrians::personHash(seed);
    person.position = {place.x, place.z};
    person.height = place.y;
    person.gait = midStride;
    person.pace = 1.4f;
    return person;
}

// With the bag, if the outfit has one.
inline PedestrianAppearance personWearing(blendiny::Pedestrians::Outfit outfit,
                                          const Vec3& place)
{
    using namespace blendiny::Pedestrians;
    const auto hasBag = outfit == Outfit::ToteBag || outfit == Outfit::Suit
                        || outfit == Outfit::CapAndBag;

    for (auto seed = 1u;; ++seed)
    {
        const auto person = personAt(place, seed);
        const auto shape = PersonShape::from(person.id);

        if (shape.outfit == outfit && (shape.bagHand != BagHand::None) == hasBag)
            return person;
    }
}

// In rows 3 m apart, walking in all directions, from 4 m to 61 m north of the
// origin.
inline eacp::Vector<PedestrianAppearance> crowdOf200()
{
    constexpr auto rows = 20;
    constexpr auto perRow = 10;
    auto crowd = eacp::Vector<PedestrianAppearance> {};

    for (auto index = 0; index < rows * perRow; ++index)
    {
        const auto row = index / perRow;
        const auto ahead = 4.f + 3.f * (float) row;
        const auto across = ((float) (index % perRow) - 4.5f) * 0.09f * ahead;

        auto person = personAt({across, 0.f, -ahead}, (std::uint32_t) index + 1);
        person.heading = 0.7f * (float) index;
        person.gait = std::fmod(0.13f * (float) index, 1.f);
        crowd.add(person);
    }

    return crowd;
}
} // namespace RenderTests
