#include "PeopleScene.h"

#include <eacp/Core/Utils/Time.h>

#include <cstdio>
#include <string>

namespace PeopleReport
{
using namespace RenderTests;
using namespace blendiny::Pedestrians;
using eacp::Time::Samples;

using People = eacp::Vector<PedestrianAppearance>;

constexpr auto width = 1920.f;
constexpr auto height = 1080.f;
constexpr auto samplesPerPixel = 4;

// Each outfit once, from the first on the left to the last on the right.
People everyOutfit(float z, bool isWaiting)
{
    constexpr auto turnedAside = 0.6f;
    auto people = People {};

    for (auto index = 0; index < numOutfits; ++index)
    {
        auto person =
            personWearing((Outfit) index, {0.95f * (float) (index - 4), 0.f, z});
        person.heading = turnedAside;
        person.isWaiting = isWaiting;
        people.add(person);
    }

    return people;
}

void savePicture(PeopleScene& scene, const People& people, const std::string& path)
{
    scene.setPeople(people);
    scene.imageNow().save(eacp::FilePath {path});
    std::printf("%s: %d people in %d draw calls, %lld triangles\n",
                path.c_str(),
                scene.people.lastDrawn().people,
                scene.people.lastDrawn().drawCalls,
                (long long) scene.people.lastDrawn().triangles);
}

void saveOutfits(PeopleScene& scene, const std::string& folder)
{
    constexpr auto narrow = 0.5f;

    scene.look({0.f, 1.6f, 9.5f}, {0.f, 0.85f, 0.f}, narrow);
    savePicture(scene, everyOutfit(0.f, true), folder + "/people-standing.png");
    savePicture(scene, everyOutfit(0.f, false), folder + "/people-walking.png");

    auto both = everyOutfit(-3.f, true);

    for (const auto& person: everyOutfit(0.f, false))
        both.add(person);

    scene.look({0.f, 6.f, 9.f}, {0.f, 0.5f, -1.2f}, narrow);
    savePicture(scene, both, folder + "/people-outfits.png");
}

// Each outfit from the side, at four moments of the walk from the back row to the
// front.
void saveStrides(PeopleScene& scene, const std::string& folder)
{
    constexpr auto numMoments = 4;
    constexpr auto narrow = 0.5f;
    constexpr auto sideways = 0.5f * std::numbers::pi_v<float>;
    auto people = People {};

    for (auto moment = 0; moment < numMoments; ++moment)
        for (auto person: everyOutfit(-2.f * (float) moment, false))
        {
            person.heading = sideways;
            person.gait = midStride + (float) moment / (float) numMoments;
            person.position.x *= 1.3f;
            people.add(person);
        }

    scene.look({0.f, 7.f, 10.f}, {0.f, 0.f, -2.6f}, narrow);
    savePicture(scene, people, folder + "/people-strides.png");

    scene.look({0.f, 1.6f, 11.f}, {0.f, 0.9f, 0.f}, narrow);
    auto backs = everyOutfit(0.f, false);

    for (auto& person: backs)
        person.heading = std::numbers::pi_v<float> + 0.6f;

    savePicture(scene, backs, folder + "/people-backs.png");
}

// The same people at each distance, seen as large as from 3 m.
void saveDistances(PeopleScene& scene, const std::string& folder)
{
    constexpr auto closest = 3.f;
    constexpr auto widthOfRow = 9.f;

    for (auto distance: {closest, 10.f, 40.f})
    {
        const auto eye = Vec3 {0.f, 1.6f, distance};
        const auto metresHigh = widthOfRow * height / width;
        scene.look(
            eye, {0.f, 0.9f, 0.f}, 2.f * std::atan(0.5f * metresHigh / distance));
        savePicture(scene,
                    everyOutfit(0.f, false),
                    folder + "/people-" + std::to_string((int) distance)
                        + "m-enlarged.png");
    }

    auto people = People {};

    for (auto distance: {closest, 10.f, 40.f})
        for (auto outfit: {Outfit::LongCoat,
                           Outfit::JacketAndSkirt,
                           Outfit::Shorts,
                           Outfit::Suit})
        {
            const auto column = (float) people.size() - 5.5f;
            people.add(
                personWearing(outfit, {0.11f * column * distance, 0.f, -distance}));
        }

    scene.look({0.f, 1.6f, 0.f}, {0.f, 1.2f, -5.f}, 0.75f);
    savePicture(scene, people, folder + "/people-3-10-40m.png");
}

struct FrameTimes
{
    std::string name;
    Samples milliseconds;
};

void measureGpu(PeopleScene& scene, const People& crowd)
{
    constexpr auto numRounds = 12;
    constexpr auto settlingFrames = 8;
    constexpr auto framesPerRound = 25;

    const auto nobody = People {};
    auto withNobody = FrameTimes {"nobody", {}};
    auto inTheOpen = FrameTimes {"200 people", {}};

    auto measure = [&](FrameTimes& times, const People& people)
    {
        for (auto frame = 0; frame < settlingFrames + framesPerRound; ++frame)
        {
            scene.setPeople(people);
            scene.imageNow();

            if (frame >= settlingFrames)
                times.milliseconds.add(
                    eacp::GPU::Device::shared().lastFrameTimings().milliseconds);
        }
    };

    for (auto round = 0; round < numRounds; ++round)
    {
        measure(withNobody, nobody);
        measure(inTheOpen, crowd);
    }

    for (const auto& times: {withNobody, inTheOpen})
        std::printf("  GPU, %s: %s\n",
                    times.name.c_str(),
                    times.milliseconds.describe().c_str());

    std::printf("  difference of the medians: %.3f ms\n",
                inTheOpen.milliseconds.median() - withNobody.milliseconds.median());
}

void measureFilling(const People& crowd)
{
    constexpr auto numRuns = 2000;
    const auto eye = Vec3 {0.f, 1.6f, 0.f};
    auto packed = blendiny::Render::PackedPeople {};
    auto times = Samples {};

    for (auto run = 0; run < numRuns; ++run)
    {
        auto stopwatch = eacp::Time::Stopwatch {};
        packed.clear();

        for (const auto& person: crowd)
            packed.add(person, eye);

        times.add(stopwatch.elapsedMilliseconds());
    }

    std::printf("filling the buffers of %d people on the CPU: %s\n",
                packed.size(),
                times.describe().c_str());
}

void reportCrowd(PeopleScene& scene, const std::string& folder)
{
    const auto crowd = crowdOf200();
    scene.look({0.f, 1.6f, 0.f}, {0.f, 1.2f, -10.f}, 1.f);
    savePicture(scene, crowd, folder + "/people-crowd.png");

    for (auto cascade = 0; cascade < scene.caster.cascadeCount(); ++cascade)
        std::printf("  cascade %d: %lld triangles\n",
                    cascade,
                    (long long) scene.caster.lastDrawn(cascade).triangles);

    for (auto hasShadows: {true, false})
    {
        std::printf("%s shadows, %.0fx%.0f\n",
                    hasShadows ? "with" : "without",
                    width,
                    height);
        scene.hasShadows = hasShadows;
        measureGpu(scene, crowd);
    }

    measureFilling(crowd);
}

void report(const std::string& folder)
{
    for (auto index = 0; index < blendiny::Render::numPersonBodies; ++index)
    {
        const auto kind = blendiny::Render::PersonBodyKind::at(index);
        const auto body = blendiny::Render::makePersonBody(kind);
        std::printf("outfit %d, %s: %d vertices, %d triangles\n",
                    (int) kind.outfit,
                    kind.detail == blendiny::Render::PersonDetail::Far ? "far"
                                                                       : "close",
                    body.vertices.size(),
                    body.indices.size() / 3);
    }

    auto scene = PeopleScene {samplesPerPixel, width, height};
    saveOutfits(scene, folder);
    saveStrides(scene, folder);
    saveDistances(scene, folder);
    reportCrowd(scene, folder);
}
} // namespace PeopleReport

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        std::puts("Usage: PeopleReport <folder for the pictures>");
        return 1;
    }

    if (!eacp::GPU::Device::shared().isValid())
    {
        std::puts("No GPU");
        return 1;
    }

    PeopleReport::report(argv[1]);
    return 0;
}
