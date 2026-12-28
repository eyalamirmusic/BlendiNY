add_library(blendiny-traffic STATIC)

target_include_directories(blendiny-traffic PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../../)

target_link_libraries(blendiny-traffic PUBLIC blendiny-world)

target_sources(blendiny-traffic PRIVATE
        ActiveRoads.cpp
        CrossingInUse.cpp
        Crossings.cpp
        Dispatch.cpp
        DisplacedVehicle.cpp
        DrivenLanes.cpp
        Fleet.cpp
        Following.cpp
        Indicators.cpp
        Junctions.cpp
        LaneRandom.cpp
        Merges.cpp
        PlayerCar.cpp
        RoadGraph.cpp
        RoadLegs.cpp
        SignalPhase.cpp
        Traffic.cpp
        VehicleAppearance.cpp
        VehicleKind.cpp
        VehicleKinds.cpp)

set_default_target_setting(blendiny-traffic)
eacp_enable_unity_build(blendiny-traffic)
add_ide_sources(blendiny-traffic)
