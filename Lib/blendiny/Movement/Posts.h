#pragma once

#include "Body.h"
#include "PlanGrid.h"

namespace blendiny::Movement
{
struct Post
{
    PlanVector centre() const { return position; }
    double reach() const { return radius; }

    PlanVector position;
    double radius = 0.0;

    // Without this it is in the way of walkers only, and near() and overlap() leave
    // it out.
    bool stopsCars = true;
};

// Round things that stand still, such as traffic light poles, found by where they
// are. They block at every height. Safe to query from several threads at once.
class Posts
{
public:
    // Their bodies' ids start here, above those of parked cars.
    static constexpr auto firstId = 1 << 24;

    Posts() = default;
    explicit Posts(const eacp::Vector<Post>& postsToUse);

    int size() const { return posts.size(); }

    // Whether the point is inside a post or closer to one than `clearance`.
    bool isWithin(PlanVector point, double clearance) const;

    // Moves the point `clearance` away from each post it is closer to. Between two
    // posts the result can be too close to one of them.
    PlanVector pushOut(PlanVector point, double clearance) const;

    // Where to aim instead of `to`, so that someone who walks straight at a post
    // gets round it rather than stopping. Still needs pushOut().
    PlanVector aimedPast(PlanVector from, PlanVector to, double clearance) const;

    bool overlap(const Body& body) const;

    // Those that reach into the circle, as round bodies that nothing can move.
    eacp::Vector<Body> near(PlanVector centre, double radius) const;

private:
    struct NumberedPost : Post
    {
        Body body() const;

        int id = 0;
    };

    PlanGrid<NumberedPost> posts;
};
} // namespace blendiny::Movement
