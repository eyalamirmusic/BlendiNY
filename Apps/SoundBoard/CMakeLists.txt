eacp_add_app(SoundBoard Main.cpp Board.cpp
        BUNDLE_ID com.eyalamir.blendiny.soundboard
        DESCRIPTION "Plays each of BlendiNY's sounds.")

target_link_libraries(SoundBoard PRIVATE
        blendiny-sound-output
        eacp-ui)

set_target_properties(SoundBoard PROPERTIES MACOSX_BUNDLE TRUE)

eacp_set_gui_subsystem(SoundBoard)
set_default_target_setting(SoundBoard)
