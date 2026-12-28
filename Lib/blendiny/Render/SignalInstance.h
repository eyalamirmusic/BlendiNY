#pragma once

#include <blendiny/Traffic/SignalPhase.h>

#include <eacp/Core/Maths/Maths.h>
#include <eacp/GPU/Codegen/PackedVertex.h>

#include <numbers>
#include <optional>

namespace blendiny::Render
{
using eacp::Maths::Vec3;

// The three lamps for one line of traffic. Yaws are World's: see World/Angles.h.
struct SignalHead
{
    // Towards the traffic that it stops.
    float yaw = 0.f;

    // Metres from the pole's axis along the local x axis of that yaw.
    float reach = 0.f;

    Traffic::StreetAxis axis = Traffic::StreetAxis::Uptown;
};

// The long arm that holds a pole's first head above the road, in place of a bracket.
struct MastArm
{
    static constexpr auto length = 6.096f;

    // Metres that the head hangs in front of the pole, towards its traffic.
    float forward = 0.f;

    // Metres above the usual height, where the road rises.
    float lift = 0.f;
};

enum class SignalSteel
{
    Light,
    Middle,
    Dark
};

struct SignalPost
{
    static constexpr auto mostHeads = 2;

    // Metres, at the pole's foot, where it is widest.
    static constexpr auto poleRadius = 0.186f;

    // World metres, on the pavement.
    Vec3 foot;
    float yaw = 0.f;

    // At most mostHeads.
    eacp::Vector<SignalHead> heads;
    std::optional<MastArm> arm;
    SignalSteel steel = SignalSteel::Light;
};

// One pole with all it holds, as the GPU reads it.
struct SignalInstance
{
    static SignalInstance from(const SignalPost& post);

    Vec3 foot;

    // The pole's yaw and its heads', in 1/65536 of a full turn, then SignalState.
    eacp::GPU::UInt16x4 anglesAndState;

    // Metres: the reach of both heads, then the arm's forward and lift.
    eacp::GPU::Float16x4 reachesAndArm;
};

static_assert(sizeof(SignalInstance) == 28);

inline constexpr auto signalRadiansPerStep =
    2.f * std::numbers::pi_v<float> / 65536.f;

// The fourth value of SignalInstance::anglesAndState. The bits of the second head
// follow those of the first.
namespace SignalState
{
constexpr auto hasFirstHead = 1u << 0;
constexpr auto firstHeadIsUptown = 1u << 2;
constexpr auto hasMastArm = 1u << 4;
constexpr auto steelIsMiddle = 1u << 5;
constexpr auto steelIsDark = 1u << 6;
} // namespace SignalState
} // namespace blendiny::Render
