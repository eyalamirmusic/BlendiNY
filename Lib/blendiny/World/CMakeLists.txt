add_library(blendiny-world STATIC)

target_include_directories(blendiny-world PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../../)

# miniz is eacp's vendored copy: eacp has no public gzip reader, and its zlib reader
# sets no limit on the size.
target_link_libraries(blendiny-world
        PUBLIC blendiny-gamedata
        PRIVATE miniz)

target_sources(blendiny-world PRIVATE
        AmenityReader.cpp
        Angles.cpp
        AvenueLanesReader.cpp
        BakedMap.cpp
        CityPlan.cpp
        CurbFleet.cpp
        FarLand.cpp
        FurnitureReader.cpp
        Gzip.cpp
        JsonFields.cpp
        PavementSurvey.cpp
        RoadMarkingReader.cpp
        RoofColours.cpp
        SidewalkSectionReader.cpp
        SkyPhoto.cpp
        Soho.cpp
        SohoLanes.cpp
        SohoMarkings.cpp
        SohoSignals.cpp
        SohoStalls.cpp
        StreetSegmentReader.cpp
        Surface.cpp
        Terrain.cpp
        Tile.cpp
        TileArchive.cpp
        TileDecoder.cpp
        TrafficLaneReader.cpp
        Tree.cpp
        TreeReader.cpp
        WaterTankSurvey.cpp
        Zlib.cpp)

set_default_target_setting(blendiny-world)
eacp_enable_unity_build(blendiny-world)
add_ide_sources(blendiny-world)
