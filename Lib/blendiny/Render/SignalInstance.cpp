#include "SignalInstance.h"

#include <array>
#include <cassert>
#include <cmath>

namespace blendiny::Render
{
namespace
{
std::uint16_t packedYaw(float radians)
{
    return (std::uint16_t) std::lround(radians / signalRadiansPerStep);
}

std::uint16_t signalStateOf(const SignalPost& post)
{
    auto state = 0u;

    for (auto head = 0; head < post.heads.size(); ++head)
    {
        state |= SignalState::hasFirstHead << head;

        if (post.heads[head].axis == Traffic::StreetAxis::Uptown)
            state |= SignalState::firstHeadIsUptown << head;
    }

    if (post.arm)
        state |= SignalState::hasMastArm;

    if (post.steel == SignalSteel::Middle)
        state |= SignalState::steelIsMiddle;

    if (post.steel == SignalSteel::Dark)
        state |= SignalState::steelIsDark;

    return (std::uint16_t) state;
}
} // namespace

SignalInstance SignalInstance::from(const SignalPost& post)
{
    assert(post.heads.size() <= SignalPost::mostHeads);

    auto heads = std::array<SignalHead, SignalPost::mostHeads> {};

    for (auto head = 0; head < post.heads.size(); ++head)
        heads[head] = post.heads[head];

    const auto arm = post.arm.value_or(MastArm {});

    return {.foot = post.foot,
            .anglesAndState = {{packedYaw(post.yaw),
                                packedYaw(heads[0].yaw),
                                packedYaw(heads[1].yaw),
                                signalStateOf(post)}},
            .reachesAndArm = eacp::GPU::Float16x4::from(
                heads[0].reach, heads[1].reach, arm.forward, arm.lift)};
}
} // namespace blendiny::Render
