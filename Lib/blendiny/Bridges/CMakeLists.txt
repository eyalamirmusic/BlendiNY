add_library(blendiny-bridges STATIC)

target_include_directories(blendiny-bridges PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../../)

target_link_libraries(blendiny-bridges PUBLIC blendiny-landmarks blendiny-shapes)

target_sources(blendiny-bridges PRIVATE
        Bridge.cpp
        Bridges.cpp
        Brooklyn.cpp
        BrooklynCables.cpp
        BrooklynDecks.cpp
        BrooklynLamps.cpp
        BrooklynPlaza.cpp
        BrooklynRails.cpp
        BrooklynRampLines.cpp
        BrooklynRamps.cpp
        BrooklynSupports.cpp
        BrooklynTowers.cpp
        BrooklynTrusses.cpp
        Cables.cpp
        Decks.cpp
        GeorgeWashington.cpp
        GeorgeWashingtonTowers.cpp
        Lamps.cpp
        Queensboro.cpp
        QueensboroTowers.cpp
        QueensboroTrusses.cpp
        Rails.cpp
        RoadLine.cpp
        StiffeningTrusses.cpp
        Supports.cpp
        Suspension.cpp
        Williamsburg.cpp
        WilliamsburgTowers.cpp)

set_default_target_setting(blendiny-bridges)
eacp_enable_unity_build(blendiny-bridges)
add_ide_sources(blendiny-bridges)
