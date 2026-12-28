add_library(blendiny-surroundings STATIC)

target_include_directories(blendiny-surroundings
        PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../../)

target_link_libraries(blendiny-surroundings
        PUBLIC blendiny-movement blendiny-sound blendiny-world)

target_sources(blendiny-surroundings PRIVATE
        CitySurroundings.cpp)

set_default_target_setting(blendiny-surroundings)
eacp_enable_unity_build(blendiny-surroundings)
add_ide_sources(blendiny-surroundings)
