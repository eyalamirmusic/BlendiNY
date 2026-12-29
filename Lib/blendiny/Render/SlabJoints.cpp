#include "SlabJoints.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

SlabJoints::SlabJoints(const Float2& distances, const Float2& pixelsToUse)
    : toJoint(distances)
    , pixels(pixelsToUse)
{
}

Float SlabJoints::darkness(float halfWidth) const
{
    return max(groundLineAt(toJoint.x(), halfWidth, pixels.x()),
               groundLineAt(toJoint.y(), halfWidth, pixels.y()));
}
} // namespace blendiny::Render
