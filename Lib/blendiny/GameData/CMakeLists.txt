add_library(blendiny-gamedata STATIC)

target_include_directories(blendiny-gamedata PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../../)

target_link_libraries(blendiny-gamedata PUBLIC eacp-core)

target_sources(blendiny-gamedata PRIVATE
        GameData.cpp)

# Nothing reads `places` yet, and it is 15.5 of city.json's 15.8 MB.
set(trimmed_data_dir "${CMAKE_CURRENT_BINARY_DIR}/Trimmed")

add_custom_command(
        OUTPUT "${trimmed_data_dir}/data/city.json"
        COMMAND ${CMAKE_COMMAND}
            "-DINPUT=${BlendiManhattan_SOURCE_DIR}/data/city.json"
            "-DOUTPUT=${trimmed_data_dir}/data/city.json"
            -DMEMBER=places
            -P "${CMAKE_CURRENT_LIST_DIR}/RemoveJsonMember.cmake"
        DEPENDS
            "${BlendiManhattan_SOURCE_DIR}/data/city.json"
            "${CMAKE_CURRENT_LIST_DIR}/RemoveJsonMember.cmake"
        COMMENT "Trimming city.json"
        VERBATIM)

# Each file is keyed by its path in Blendi's repository.
res_embed_add(blendiny-gamedata
        FILES "${trimmed_data_dir}/data/city.json"
        DEPENDS "${trimmed_data_dir}/data/city.json"
        BASE_DIRECTORY "${trimmed_data_dir}"
        NAMESPACE BlendiNYTrimmedGameData
        CATEGORY  BlendiNYGameData)

res_embed_add(blendiny-gamedata
        FILES
            "${BlendiManhattan_SOURCE_DIR}/data/airmap.bin"
            "${BlendiManhattan_SOURCE_DIR}/data/avenue-lanes.bin"
            "${BlendiManhattan_SOURCE_DIR}/data/city-pave-asphalt-diff.webp"
            "${BlendiManhattan_SOURCE_DIR}/data/city-pave-asphalt-nor_gl.webp"
            "${BlendiManhattan_SOURCE_DIR}/data/city-pave-grass-diff.webp"
            "${BlendiManhattan_SOURCE_DIR}/data/city-pave-grass-nor_gl.webp"
            "${BlendiManhattan_SOURCE_DIR}/data/curb-fleet.bin"
            "${BlendiManhattan_SOURCE_DIR}/data/daylight.bin"
            "${BlendiManhattan_SOURCE_DIR}/data/greene-street-aoh.jpg"
            "${BlendiManhattan_SOURCE_DIR}/data/greene-street-normal.jpg"
            "${BlendiManhattan_SOURCE_DIR}/data/greene-street-pave.jpg"
            "${BlendiManhattan_SOURCE_DIR}/data/greene-street-slab.jpg"
            "${BlendiManhattan_SOURCE_DIR}/data/horizon.json"
            "${BlendiManhattan_SOURCE_DIR}/data/radiance.bin"
            "${BlendiManhattan_SOURCE_DIR}/data/relief.bin"
            "${BlendiManhattan_SOURCE_DIR}/data/roof-color.bin"
            "${BlendiManhattan_SOURCE_DIR}/data/soho.json"
            "${BlendiManhattan_SOURCE_DIR}/data/wall-ashlar.webp"
            "${BlendiManhattan_SOURCE_DIR}/data/wall-clinker.webp"
            "${BlendiManhattan_SOURCE_DIR}/data/wall-common.webp"
            "${BlendiManhattan_SOURCE_DIR}/data/wall-mineral.webp"
            "${BlendiManhattan_SOURCE_DIR}/data/wearing.bin"
            "${BlendiManhattan_SOURCE_DIR}/data/world-index.json"
            "${BlendiManhattan_SOURCE_DIR}/data/world.pak"
            "${BlendiManhattan_SOURCE_DIR}/LICENSE"
            "${BlendiManhattan_SOURCE_DIR}/NOTICES.md"
            "${BlendiManhattan_SOURCE_DIR}/ASSET_NOTICES.json"
        BASE_DIRECTORY "${BlendiManhattan_SOURCE_DIR}"
        NAMESPACE BlendiNYGameData
        CATEGORY  BlendiNYGameData)

set(extracted_data_dir "${CMAKE_CURRENT_BINARY_DIR}/Extracted")

add_custom_command(
        OUTPUT "${extracted_data_dir}/city/style.base64"
        COMMAND ${CMAKE_COMMAND}
            "-DINPUT=${BlendiManhattan_SOURCE_DIR}/city/style.js"
            "-DOUTPUT=${extracted_data_dir}/city/style.base64"
            -P "${CMAKE_CURRENT_LIST_DIR}/ExtractStyleTable.cmake"
        DEPENDS
            "${BlendiManhattan_SOURCE_DIR}/city/style.js"
            "${CMAKE_CURRENT_LIST_DIR}/ExtractStyleTable.cmake"
        COMMENT "Extracting the style table"
        VERBATIM)

add_custom_command(
        OUTPUT "${extracted_data_dir}/city/water-tanks.base36"
        COMMAND ${CMAKE_COMMAND}
            "-DINPUT=${BlendiManhattan_SOURCE_DIR}/city/roofs.js"
            "-DOUTPUT=${extracted_data_dir}/city/water-tanks.base36"
            -P "${CMAKE_CURRENT_LIST_DIR}/ExtractWaterTanks.cmake"
        DEPENDS
            "${BlendiManhattan_SOURCE_DIR}/city/roofs.js"
            "${CMAKE_CURRENT_LIST_DIR}/ExtractWaterTanks.cmake"
        COMMENT "Extracting the list of water tanks"
        VERBATIM)

add_custom_command(
        OUTPUT "${extracted_data_dir}/parts/stride-curves.csv"
        COMMAND ${CMAKE_COMMAND}
            "-DINPUT=${BlendiManhattan_SOURCE_DIR}/parts/walkers.js"
            "-DOUTPUT=${extracted_data_dir}/parts/stride-curves.csv"
            -P "${CMAKE_CURRENT_LIST_DIR}/ExtractStrideCurves.cmake"
        DEPENDS
            "${BlendiManhattan_SOURCE_DIR}/parts/walkers.js"
            "${CMAKE_CURRENT_LIST_DIR}/ExtractStrideCurves.cmake"
        COMMENT "Extracting the recorded strides"
        VERBATIM)

# Not files of Blendi's, but tables inside city/style.js, city/roofs.js and
# parts/walkers.js.
res_embed_add(blendiny-gamedata
        FILES
            "${extracted_data_dir}/city/style.base64"
            "${extracted_data_dir}/city/water-tanks.base36"
            "${extracted_data_dir}/parts/stride-curves.csv"
        DEPENDS
            "${extracted_data_dir}/city/style.base64"
            "${extracted_data_dir}/city/water-tanks.base36"
            "${extracted_data_dir}/parts/stride-curves.csv"
        BASE_DIRECTORY "${extracted_data_dir}"
        NAMESPACE BlendiNYExtractedGameData
        CATEGORY  BlendiNYGameData)

set_default_target_setting(blendiny-gamedata)
eacp_enable_unity_build(blendiny-gamedata)
add_ide_sources(blendiny-gamedata)
