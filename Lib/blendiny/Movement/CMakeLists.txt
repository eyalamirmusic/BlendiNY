add_library(blendiny-movement STATIC)

target_include_directories(blendiny-movement PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../../)

target_link_libraries(blendiny-movement
        PUBLIC blendiny-world
        PRIVATE blendiny-shapes)

target_sources(blendiny-movement PRIVATE
        Boarding.cpp
        Body.cpp
        Car.cpp
        CarContact.cpp
        CollisionWorld.cpp
        Footprints.cpp
        GroundLevels.cpp
        ParkedBodies.cpp
        Posts.cpp
        RoundContact.cpp
        StandingPlace.cpp
        StruckBodies.cpp
        Walker.cpp)

set_default_target_setting(blendiny-movement)
eacp_enable_unity_build(blendiny-movement)
add_ide_sources(blendiny-movement)
