#include "Common.h"

#include <blendiny/World/CityPlan.h>

using namespace nano;
using namespace blendiny::World;

namespace CityPlanTests
{
std::string errorFromPlan(std::string_view json)
{
    return WorldTests::errorFrom([&] { CityPlan::parse(json); });
}

auto tEmbedded = test("CityPlan/readsTheEmbeddedPlan") = []
{
    auto plan = CityPlan::embedded();
    auto numShorePoints = 0;

    for (auto& ring: plan.shoreline)
        numShorePoints += ring.size();

    check(plan.shoreline.size() == 36);
    check(numShorePoints == 1729);
    check(plan.shoreline[0][0] == PointXZ {1600.f, 4006.f});

    check(plan.sohoFootprints.size() == 330);
    check(plan.sohoFootprints.at(1002962)[0] == PointXZ {-134.501f, 141.341f});

    check(plan.streetNames.size() == 1465);
    check(plan.streetNames[0] == "Laight Street");
};

auto tMalformed = test("CityPlan/malformedPlansAreErrors") = []
{
    check(errorFromPlan(R"({"shore":[],"shell":{},"streets":[]})").empty());

    check(errorFromPlan(R"({"shore":[],"shell":{}})")
          == "city.json: there is no 'streets' member");
    check(errorFromPlan(R"({"shore":[[[1,2],[3]]],"shell":{},"streets":[]})")
          == "city.json: a point has 1 elements instead of 2");
    check(errorFromPlan(R"({"shore":[],"shell":{"x":[]},"streets":[]})")
          == "city.json: 'x' is not a BIN");
    check(errorFromPlan(R"({"shore":[],"shell":{)").starts_with("city.json: "));
    check(errorFromPlan(R"({"shore":[],"shell":{},"streets":[]} x)")
              .starts_with("city.json: "));
};
} // namespace CityPlanTests
