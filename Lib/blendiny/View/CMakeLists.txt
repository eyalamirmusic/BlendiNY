add_library(blendiny-view STATIC)

target_include_directories(blendiny-view PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../../)

target_link_libraries(blendiny-view PUBLIC blendiny-movement eacp-gpu)

target_sources(blendiny-view PRIVATE
        CameraPose.cpp
        CarCamera.cpp
        Driver.cpp
        Flight.cpp
        FlyingCamera.cpp
        Player.cpp)

set_default_target_setting(blendiny-view)
eacp_enable_unity_build(blendiny-view)
add_ide_sources(blendiny-view)
