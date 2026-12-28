add_library(blendiny-city STATIC)

target_include_directories(blendiny-city PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../../)

target_link_libraries(blendiny-city PUBLIC
        blendiny-bridges
        blendiny-landmarks
        blendiny-movement
        blendiny-render
        blendiny-shapes)

target_sources(blendiny-city PRIVATE
        CityMeshes.cpp
        CityTrees.cpp
        FarLandMeshes.cpp
        MastArms.cpp
        ParkedCars.cpp
        ParkedLooks.cpp
        Ponds.cpp
        RoadPaint.cpp
        Rods.cpp
        SolidPosts.cpp
        SportsGrounds.cpp
        StonePiers.cpp
        StreetFurniture.cpp
        TrafficSignals.cpp)

set_default_target_setting(blendiny-city)
eacp_enable_unity_build(blendiny-city)
add_ide_sources(blendiny-city)
