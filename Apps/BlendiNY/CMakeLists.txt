eacp_add_app(BlendiNY
        CarBody.cpp
        CityPeople.cpp
        CitySound.cpp
        CityTraffic.cpp
        CityView.cpp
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
        MakeASound::MSamplerPlayer)

set_target_properties(BlendiNY PROPERTIES MACOSX_BUNDLE TRUE)

eacp_set_gui_subsystem(BlendiNY)
set_default_target_setting(BlendiNY)
