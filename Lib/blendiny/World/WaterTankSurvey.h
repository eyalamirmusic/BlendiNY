#pragma once

#include <map>
#include <string_view>

namespace blendiny::World
{
// The buildings whose owners reported inspecting a rooftop water tank.
class WaterTankSurvey
{
public:
    // Stands for three or more.
    static constexpr auto mostTanks = 3;

    // From the base-36 numbers inside Blendi's city/roofs.js. Throws
    // std::runtime_error when malformed.
    explicit WaterTankSurvey(std::string_view base36Numbers);

    static WaterTankSurvey embedded();

    // From 0 to mostTanks.
    int tanksOn(int bin) const;

    int numBuildings() const { return (int) tanks.size(); }

private:
    std::map<int, int> tanks;
};
} // namespace blendiny::World
