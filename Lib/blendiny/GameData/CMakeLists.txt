add_library(blendiny-gamedata STATIC)

target_include_directories(blendiny-gamedata PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../../)

target_link_libraries(blendiny-gamedata PUBLIC eacp-core)

target_sources(blendiny-gamedata PRIVATE
        GameData.cpp)

# Each file is keyed by its path in Blendi's repository.
res_embed_add(blendiny-gamedata
        FILES
            "${BlendiManhattan_SOURCE_DIR}/data/city.json"
            "${BlendiManhattan_SOURCE_DIR}/data/relief.bin"
            "${BlendiManhattan_SOURCE_DIR}/data/soho.json"
            "${BlendiManhattan_SOURCE_DIR}/data/world-index.json"
            "${BlendiManhattan_SOURCE_DIR}/data/world.pak"
            "${BlendiManhattan_SOURCE_DIR}/LICENSE"
            "${BlendiManhattan_SOURCE_DIR}/NOTICES.md"
            "${BlendiManhattan_SOURCE_DIR}/ASSET_NOTICES.json"
        BASE_DIRECTORY "${BlendiManhattan_SOURCE_DIR}"
        NAMESPACE BlendiNYGameData
        CATEGORY  BlendiNYGameData)

set_default_target_setting(blendiny-gamedata)
eacp_enable_unity_build(blendiny-gamedata)
add_ide_sources(blendiny-gamedata)
