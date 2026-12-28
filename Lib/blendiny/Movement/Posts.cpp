#include "Posts.h"

#include <cmath>

namespace blendiny::Movement
{
namespace
{
PlanVector between(PlanVector from, PlanVector to)
{
    return {to.x - from.x, to.z - from.z};
}

double lengthOf(PlanVector vector)
{
    return std::hypot(vector.x, vector.z);
}
} // namespace

Body Posts::NumberedPost::body() const
{
    return {.id = id,
            .pose = {position.x, position.z},
            .halfLength = radius,
            .halfWidth = radius,
            .isRound = true};
}

Posts::Posts(const eacp::Vector<Post>& postsToUse)
{
    auto numbered = eacp::Vector<NumberedPost> {};
    numbered.reserve(postsToUse.size());

    for (auto& post: postsToUse)
        numbered.add(NumberedPost {post, firstId + numbered.size()});

    posts = PlanGrid<NumberedPost> {numbered};
}

bool Posts::isWithin(PlanVector point, double clearance) const
{
    auto found = false;

    posts.forEachWithin(point,
                        clearance,
                        [&](const Post& post)
                        {
                            auto distance = lengthOf(between(post.position, point));
                            found |= distance < post.radius + clearance;
                        });

    return found;
}

PlanVector Posts::pushOut(PlanVector point, double clearance) const
{
    auto pushed = point;

    posts.forEachWithin(point,
                        2.0 * clearance,
                        [&](const Post& post)
                        {
                            auto& [x, z] = post.position;
                            auto offset = between(post.position, pushed);
                            auto distance = lengthOf(offset);
                            auto wanted = post.radius + clearance;

                            if (distance >= wanted)
                                return;

                            if (distance == 0.0)
                                pushed = {x + wanted, z};
                            else
                                pushed = {x + offset.x * wanted / distance,
                                          z + offset.z * wanted / distance};
                        });

    return pushed;
}

PlanVector Posts::aimedPast(PlanVector from, PlanVector to, double clearance) const
{
    constexpr auto leastShareSideways = 0.5;

    auto step = between(from, to);
    auto length = lengthOf(step);
    auto aim = to;

    posts.forEachWithin(
        to,
        clearance,
        [&](const Post& post)
        {
            auto offset = between(post.position, from);
            auto distance = lengthOf(offset);
            auto isApproaching = offset.x * step.x + offset.z * step.z < 0.0;

            if (!isApproaching || distance == 0.0)
                return;

            auto passesOnTheRight = step.x * offset.z - step.z * offset.x >= 0.0;
            auto side = passesOnTheRight ? 1.0 : -1.0;
            auto around =
                PlanVector {side * offset.z / distance, -side * offset.x / distance};
            auto sideways = step.x * around.x + step.z * around.z;
            auto wanted = leastShareSideways * length;

            if (sideways < wanted)
                aim = {from.x + wanted * around.x, from.z + wanted * around.z};
        });

    return aim;
}

bool Posts::overlap(const Body& body) const
{
    auto found = false;

    posts.forEachWithin(
        {body.pose.x, body.pose.z},
        std::hypot(body.halfLength, body.halfWidth),
        [&](const NumberedPost& post)
        {
            found =
                found
                || (post.stopsCars && contactBetween(body, post.body()).has_value());
        });

    return found;
}

eacp::Vector<Body> Posts::near(PlanVector centre, double radius) const
{
    auto found = eacp::Vector<Body> {};

    posts.forEachWithin(centre,
                        radius,
                        [&](const NumberedPost& post)
                        {
                            if (post.stopsCars)
                                found.add(post.body());
                        });

    return found;
}
} // namespace blendiny::Movement
