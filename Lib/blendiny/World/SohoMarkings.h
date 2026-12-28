#pragma once

#include "Soho.h"
#include "Tile.h"

namespace blendiny::World
{
// The crosswalks, lane markings and box junction of SoHo's own streets, which the
// archive's tiles leave out.
class SohoMarkings
{
public:
    explicit SohoMarkings(const Soho& soho);

    // Adds those with their centre in the tile, and removes the archive's own that
    // they replace.
    void addTo(Tile& tile) const;

    const eacp::Vector<RoadMarking>& all() const { return markings; }

private:
    eacp::Vector<RoadMarking> markings;
};
} // namespace blendiny::World
