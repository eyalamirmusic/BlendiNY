add_library(blendiny-world STATIC)

target_include_directories(blendiny-world PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../../)

# miniz is eacp's vendored copy: eacp has no public gzip reader.
target_link_libraries(blendiny-world
        PUBLIC blendiny-gamedata
        PRIVATE miniz)

target_sources(blendiny-world PRIVATE
        CityPlan.cpp
        Gzip.cpp
        JsonFields.cpp
        Soho.cpp
        Terrain.cpp
        Tile.cpp
        TileArchive.cpp
        TileDecoder.cpp)

set_default_target_setting(blendiny-world)
eacp_enable_unity_build(blendiny-world)
add_ide_sources(blendiny-world)
