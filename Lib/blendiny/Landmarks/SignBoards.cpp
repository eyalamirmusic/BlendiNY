#include "SignBoards.h"

#include <cmath>

namespace blendiny::Landmarks::SignBoards
{
Frame Edge::frame() const
{
    return {.centre = {(from.x + to.x) * 0.5f, (from.z + to.z) * 0.5f},
            .turn = std::atan2(from.z - to.z, to.x - from.x)};
}

float Edge::length() const
{
    return std::hypot(to.x - from.x, to.z - from.z);
}

Solid sign(const Shapes::ScreenPicture& picture,
           const eacp::Maths::Vec3& middle,
           float width,
           float height,
           float depth)
{
    return {.shape = Screen {.picture = picture,
                             .middle = middle,
                             .width = width,
                             .height = height,
                             .depth = depth,
                             .bendRadius = 0.f},
            .colour = cabinet};
}

SolidGroup signsOn(const Edge& edge, std::initializer_list<WallSign> signs)
{
    constexpr auto intoWall = 0.35f;
    auto group = SolidGroup {{edge.frame()}, {}};

    for (auto& [picture, along, middle, reach, width, height]: signs)
        group.solids.add(
            sign(picture, {along, middle, reach}, width, height, reach + intoWall));

    return group;
}

SolidGroup drumSign(World::PointXZ axis, const DrumSign& sign, float depth)
{
    auto turn = (sign.fromTurn + sign.toTurn) * 0.5f;
    auto width = (sign.toTurn - sign.fromTurn) * sign.radius;

    return {{{axis, turn}},
            {{.shape = Screen {.picture = sign.picture,
                               .middle = {0.f, sign.middle, sign.radius},
                               .width = width,
                               .height = sign.height,
                               .depth = depth,
                               .bendRadius = sign.radius},
              .colour = cabinet}}};
}

Solid block(const eacp::Maths::Vec3& middle,
            const eacp::Maths::Vec3& size,
            Shapes::SrgbColour colour)
{
    return {.shape = box(middle, size), .colour = colour};
}

Solid bar(const eacp::Maths::Vec3& from,
          const eacp::Maths::Vec3& to,
          float thickness,
          Shapes::SrgbColour colour)
{
    return {.shape = Beam {.from = from, .to = to, .thickness = thickness},
            .colour = colour};
}
} // namespace blendiny::Landmarks::SignBoards
