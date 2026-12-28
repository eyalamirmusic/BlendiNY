add_library(blendiny-sound-output STATIC)

target_include_directories(blendiny-sound-output PUBLIC
        ${CMAKE_CURRENT_LIST_DIR}/../../)

target_link_libraries(blendiny-sound-output
        PUBLIC blendiny-sound eacp-core
        PRIVATE MakeASound MakeASound::Files)

target_sources(blendiny-sound-output PRIVATE
        ClipCatalogue.cpp
        DeviceStream.cpp
        MixedScene.cpp
        Speakers.cpp
        WavFiles.cpp)

set_default_target_setting(blendiny-sound-output)
eacp_enable_unity_build(blendiny-sound-output)
add_ide_sources(blendiny-sound-output)
