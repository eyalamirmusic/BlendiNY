add_library(blendiny-credits STATIC)

target_include_directories(blendiny-credits PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../../)

target_link_libraries(blendiny-credits PUBLIC blendiny-gamedata eacp-core)

target_sources(blendiny-credits PRIVATE
        Credits.cpp
        NoiseNotice.cpp
        Notices.cpp
        WebPNotice.cpp)

set_default_target_setting(blendiny-credits)
eacp_enable_unity_build(blendiny-credits)
add_ide_sources(blendiny-credits)
