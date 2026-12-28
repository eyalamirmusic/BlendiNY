#include "Bridges.h"

#include "BridgeEntries.h"

namespace blendiny::Bridges
{
eacp::Vector<Bridge> allBridges(const World::Terrain& terrain)
{
    return {williamsburg(terrain),
            queensboro(terrain),
            georgeWashington(terrain),
            brooklyn(terrain)};
}
} // namespace blendiny::Bridges
