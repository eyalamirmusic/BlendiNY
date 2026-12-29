add_library(blendiny-shapes STATIC)

target_include_directories(blendiny-shapes PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../../)

target_link_libraries(blendiny-shapes PUBLIC blendiny-world)

target_sources(blendiny-shapes PRIVATE
        BuildingLook.cpp
        BuildingMesh.cpp
        BuildingPrisms.cpp
        FarBuildings.cpp
        FarTreeCrowns.cpp
        GroundedStoreys.cpp
        GroundMesh.cpp
        KerbStrips.cpp
        LeafMask.cpp
        LeafyTrees.cpp
        Parapets.cpp
        Rings.cpp
        RoadMarkingMesh.cpp
        RoadwayMap.cpp
        RoofDetailMesh.cpp
        RoofDetails.cpp
        RoofFrame.cpp
        SohoBlocks.cpp
        SohoBuildings.cpp
        SohoCovers.cpp
        SohoGround.cpp
        SohoSlabs.cpp
        TreeCrowns.cpp
        TreeShapes.cpp
        Triangulate.cpp
        TunnelRoads.cpp
        WallRecords.cpp
        WaterTanks.cpp)

set_default_target_setting(blendiny-shapes)
eacp_enable_unity_build(blendiny-shapes)
add_ide_sources(blendiny-shapes)
