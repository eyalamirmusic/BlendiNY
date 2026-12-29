eacp_add_app(BlendiNY
        CarBody.cpp
        CityControls.cpp
        CityPeople.cpp
        CitySound.cpp
        CityTraffic.cpp
        CityView.cpp
        CreditsLayout.cpp
        CreditsRenderer.cpp
        CreditsScreen.cpp
        FlightKeys.cpp
        HeldKeys.cpp
        LoadedCity.cpp
        Main.cpp
        MovedParkedCars.cpp
        Offscreen.cpp
        Options.cpp
        Sight.cpp
        StruckCars.cpp
        TrafficBodies.cpp
        BUNDLE_ID com.eyalamir.blendiny
        DESCRIPTION "An unofficial native port of Blendi's Manhattan.")

target_link_libraries(BlendiNY PRIVATE
        blendiny-city
        blendiny-credits
        blendiny-gamedata
        blendiny-pedestrians
        blendiny-shapes
        blendiny-sound-output
        blendiny-surroundings
        blendiny-traffic
        blendiny-view
        eacp-gpu
        eacp-models
        eacp-models-blocks
        eacp-ui
        MakeASound::MSamplerPlayer)

set_target_properties(BlendiNY PROPERTIES MACOSX_BUNDLE TRUE)

# Prebuilt: the .icns eacp makes from an IMAGE shows noise at 16 and 32 pixels.
eacp_set_app_icon(BlendiNY
        ICNS "${CMAKE_CURRENT_SOURCE_DIR}/Icon/Icon.icns"
        ICO "${CMAKE_CURRENT_SOURCE_DIR}/Icon/Icon.ico")

eacp_set_gui_subsystem(BlendiNY)
set_default_target_setting(BlendiNY)
