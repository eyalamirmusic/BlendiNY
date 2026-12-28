add_library(blendiny-sound STATIC)

target_include_directories(blendiny-sound PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../../)

target_link_libraries(blendiny-sound PUBLIC eacp-core)

target_sources(blendiny-sound PRIVATE
        Ambience.cpp
        Buses.cpp
        CityEvents.cpp
        ClipBank.cpp
        ClipTools.cpp
        Glide.cpp
        Listener.cpp
        Mixer.cpp
        ParkClips.cpp
        RideClips.cpp
        StreetClips.cpp
        VehicleClips.cpp
        Voice.cpp
        WalkingSteps.cpp)

set_default_target_setting(blendiny-sound)
eacp_enable_unity_build(blendiny-sound)
add_ide_sources(blendiny-sound)
