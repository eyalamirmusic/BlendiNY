#include <blendiny/Pedestrians/PersonHash.h>
#include <blendiny/Pedestrians/PersonPose.h>

#include <algorithm>
#include <chrono>
#include <cstdio>

using namespace blendiny::Pedestrians;

namespace PersonPoseReport
{
constexpr auto numPeople = 200;

template <typename Work>
double averageMicroseconds(int numRuns, Work&& work)
{
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();

    for (auto run = 0; run < numRuns; ++run)
        work(run);

    return std::chrono::duration<double, std::micro> {Clock::now() - start}.count()
           / numRuns;
}

eacp::Vector<PersonShape> crowd()
{
    auto shapes = eacp::Vector<PersonShape> {};

    for (auto index = 1u; index <= numPeople; ++index)
        shapes.add(PersonShape::from(personHash(index)));

    return shapes;
}

void reportTimes(const eacp::Vector<PersonShape>& shapes)
{
    auto sum = 0.f;

    const auto shaping =
        averageMicroseconds(500, [&](int) { sum += crowd()[0].scale; });
    const auto posing = averageMicroseconds(
        5000,
        [&](int run)
        {
            for (auto& shape: shapes)
            {
                const auto gait = shape.startGait + (float) run * 0.013f;
                const auto pose = PersonPose::of(shape, {gait, 1.4f, 1.f});
                sum += pose[Bone::LeftHand].values[13];
            }
        });

    std::printf("shaping %d people: %.1f us\n", numPeople, shaping);
    std::printf("posing %d people: %.1f us (%.1f)\n", numPeople, posing, sum);
}

void reportBobbing(const eacp::Vector<PersonShape>& shapes)
{
    std::printf("stride / scale, hip heights / scale\n");

    for (auto index = 0; index < 12; ++index)
    {
        const auto& shape = shapes[index];
        auto lowest = 10.f;
        auto highest = 0.f;

        for (auto step = 0; step < 200; ++step)
        {
            const auto pose =
                PersonPose::of(shape, {(float) step / 200.f, 1.4f, 1.f});
            const auto hips = eacp::Maths::transformPoint(
                pose[Bone::Hips], restPivotOf(Bone::Hips, shape.outfit));
            lowest = std::min(lowest, hips.y / shape.scale);
            highest = std::max(highest, hips.y / shape.scale);
        }

        std::printf(
            "%.3f  %.4f to %.4f\n", shape.stride / shape.scale, lowest, highest);
    }
}
} // namespace PersonPoseReport

int main()
{
    const auto shapes = PersonPoseReport::crowd();
    PersonPoseReport::reportTimes(shapes);
    PersonPoseReport::reportBobbing(shapes);
}
