add_library(blendiny-landmarks STATIC)

target_include_directories(blendiny-landmarks PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../../)

target_link_libraries(blendiny-landmarks PUBLIC blendiny-shapes blendiny-world)

target_sources(blendiny-landmarks PRIVATE
        BoxTowers.cpp
        Bridgemarket.cpp
        BryantCourt.cpp
        Chrysler.cpp
        ChryslerCrown.cpp
        ChryslerEagles.cpp
        EmpireState.cpp
        EmpireStateCrown.cpp
        Farley.cpp
        Flatiron.cpp
        FlatironOrnament.cpp
        FortWood.cpp
        HuntPedestal.cpp
        GrandCentral.cpp
        GrandCentralFronts.cpp
        LandmarkShape.cpp
        Landmarks.cpp
        LoftShape.cpp
        MadisonSquareGarden.cpp
        MadisonSquareGardenWings.cpp
        Metropolitan.cpp
        MetropolitanPavilion.cpp
        MetropolitanPlaza.cpp
        MetropolitanWings.cpp
        OneWorldTrade.cpp
        OneWorldTradeMast.cpp
        Paving.cpp
        PennTwo.cpp
        RoofsAndPanels.cpp
        RoundedPlan.cpp
        SetbackTowers.cpp
        SolidShapes.cpp
        StPatrick.cpp
        StPatrickBody.cpp
        StPatrickEastEnd.cpp
        StPatrickFront.cpp
        StPatrickTowers.cpp
        SteppedTier.cpp
        TierStack.cpp
        WashingtonArch.cpp
        Woolworth.cpp)

set_default_target_setting(blendiny-landmarks)
eacp_enable_unity_build(blendiny-landmarks)
add_ide_sources(blendiny-landmarks)
