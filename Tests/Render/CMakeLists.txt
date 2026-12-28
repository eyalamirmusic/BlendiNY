nano_add_executable(RenderTests
        SOURCES
            BakedLightTests.cpp
            BouncedLightTests.cpp
            CarDetailTests.cpp
            CarRendererTests.cpp
            CarShadowTests.cpp
            CarShapesTests.cpp
            CloseTreesTests.cpp
            ColourResponseReference.cpp
            ColourResponseTests.cpp
            ContactShadeTests.cpp
            FacadeTests.cpp
            GlassTests.cpp
            GroundPatternsTests.cpp
            HorizonFadeTests.cpp
            LightTests.cpp
            MeshRendererTests.cpp
            MeshTests.cpp
            MetalShaderTests.cpp
            PeopleRendererTests.cpp
            PersonBodyTests.cpp
            RoadPaintRendererTests.cpp
            RodRendererTests.cpp
            RoofDetailRendererTests.cpp
            SceneSurfaceTests.cpp
            SceneTargetTests.cpp
            ScreenRendererTests.cpp
            ShadowCasterTests.cpp
            ShadowReceivingTests.cpp
            SignalRendererTests.cpp
            SignalShapesTests.cpp
            SkyDomeTests.cpp
            SkyExposureReference.cpp
            SkyExposureTests.cpp
            StreetObjectRendererTests.cpp
            StreetObjectShapesTests.cpp
            SunHighlightTests.cpp
            TreeRendererTests.cpp
            TreeShadowTests.cpp
            WallRendererTests.cpp
            WaterRendererTests.cpp
        TARGETS blendiny-render eacp-test-support
        PROPERTIES SKIP_REGULAR_EXPRESSION "SKIPPED: no GPU")

# Run by hand with a folder: it saves pictures of people and measures 200 of them.
add_executable(PeopleReport PeopleReport.cpp)
target_link_libraries(PeopleReport PRIVATE
        blendiny-render
        eacp-test-support
        NanoTest)
set_default_target_setting(PeopleReport)

# Run by hand with a folder: it saves pictures of rods and measures 5,000 of them.
add_executable(RodReport RodReport.cpp)
target_link_libraries(RodReport PRIVATE
        blendiny-render
        eacp-test-support
        NanoTest)
set_default_target_setting(RodReport)
