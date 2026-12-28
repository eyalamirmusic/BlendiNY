#include "MidtownDrives.h"

#include <cstdlib>

using namespace nano;

namespace
{
auto numDrives = 40;
auto seed = 7u;
} // namespace

auto tLongMidtownDrives = test("LongMidtownDrives/neverInsideAnotherCar") = []
{
    auto drives = PlayerInTrafficTests::MidtownDrives {numDrives, seed};
    drives.log();
    drives.checkNothingWentWrong();
    check(drives.numDrives > 0.75 * numDrives);
    check(drives.numHits > numDrives);
    check(drives.numPushed > 0.5 * numDrives);
    check(drives.numStruck > 0);
};

// Takes the number of drives, 40 if left out, and the seed that they come from.
int main(int numArguments, char** arguments)
{
    if (numArguments > 1)
        numDrives = std::atoi(arguments[1]);

    if (numArguments > 2)
        seed = (unsigned) std::atoi(arguments[2]);

    return nano::run(1, arguments);
}
