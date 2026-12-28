#include "Common.h"

#include <blendiny/World/Surface.h>

using namespace nano;
using namespace blendiny::World;

namespace SurfaceTests
{
auto tCodes = test("Surface/codesHaveBlendisNames") = []
{
    check(surfaceFromCode(0) == Surface::Asphalt);
    check(surfaceFromCode(1) == Surface::Flags);
    check(surfaceFromCode(2) == Surface::Land);
    check(surfaceFromCode(3) == Surface::Park);
    check(surfaceFromCode(4) == Surface::Trail);
    check(surfaceFromCode(5) == Surface::Stone);
    check(surfaceFromCode(6) == Surface::Water);
    check(surfaceFromCode(7) == Surface::Playing);
    check(surfaceFromCode(8) == Surface::Turf);
    check(surfaceFromCode(9) == Surface::Sand);
    check(surfaceFromCode(10) == Surface::Rail);
    check(surfaceFromCode(11) == Surface::Curb);
};

auto tUnknownCodes = test("Surface/unknownCodesAreErrors") = []
{
    for (auto code: {-1, 12})
        check(WorldTests::errorFrom([&] { surfaceFromCode(code); })
              == "unknown surface code " + std::to_string(code));
};
} // namespace SurfaceTests
