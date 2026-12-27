eacp_add_app(BlendiNY Main.cpp
        BUNDLE_ID com.eyalamir.blendiny
        DESCRIPTION "An unofficial native port of Blendi's Manhattan.")

target_link_libraries(BlendiNY PRIVATE
        blendiny-gamedata
        eacp-gpu
        eacp-models
        eacp-models-blocks
        MakeASound::MSamplerPlayer)

set_target_properties(BlendiNY PROPERTIES MACOSX_BUNDLE TRUE)

eacp_set_gui_subsystem(BlendiNY)
set_default_target_setting(BlendiNY)
