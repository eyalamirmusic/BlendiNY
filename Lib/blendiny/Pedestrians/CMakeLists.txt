add_library(blendiny-pedestrians STATIC)

target_include_directories(blendiny-pedestrians PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../../)

target_link_libraries(blendiny-pedestrians
        PUBLIC blendiny-bridges blendiny-movement blendiny-traffic blendiny-world
        PRIVATE blendiny-gamedata blendiny-shapes)

target_sources(blendiny-pedestrians PRIVATE
        CarInTheWay.cpp
        CrossingDemand.cpp
        CrossingPath.cpp
        CrossingWalkers.cpp
        Crossings.cpp
        CrosswalkSpans.cpp
        PersonHash.cpp
        PersonPose.cpp
        PersonShape.cpp
        PersonSkeleton.cpp
        PushedPeople.cpp
        RecordedStride.cpp
        RouteObstacles.cpp
        RoutesRoundObstacles.cpp
        SidewalkRoom.cpp
        SidewalkRoute.cpp
        SidewalkRoutes.cpp
        SohoLoops.cpp
        StepsAside.cpp
        TouchedPeople.cpp
        WalkSignal.cpp
        WalkerMotion.cpp
        WalkerSpacing.cpp
        Wardrobe.cpp)

set_default_target_setting(blendiny-pedestrians)
eacp_enable_unity_build(blendiny-pedestrians)
add_ide_sources(blendiny-pedestrians)
