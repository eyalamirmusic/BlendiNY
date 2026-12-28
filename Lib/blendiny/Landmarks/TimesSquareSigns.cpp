#include "TimesSquareSigns.h"

#include "LandmarkEntries.h"
#include "TierStack.h"

namespace blendiny::Landmarks
{
Landmark TimesSquareSigns::keptBuilding(const std::string& name,
                                        int bin,
                                        World::PointXZ middleOfOutline)
{
    auto landmark = Landmark {};
    landmark.name = name;
    landmark.bins = {bin};
    landmark.keepsBuilding = true;
    landmark.frame = {middleOfOutline, Towers::gridTurn};
    return landmark;
}

eacp::Vector<Landmark> timesSquareSigns()
{
    using namespace TimesSquareSigns;

    return {astorPlaza(),
            bowTieBuilding(),
            fourTimesSquare(),
            marriottMarquis(),
            paramountBuilding(),
            sevenTimesSquare(),
            threeTimesSquare()};
}
} // namespace blendiny::Landmarks
