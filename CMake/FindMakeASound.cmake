include(CPM)

# Call after find_package(eacp), whose copy it uses. Only audio output and
# MSampler, with its Ogg Vorbis loader, are on.
CPMAddPackage(
        NAME MakeASound
        GITHUB_REPOSITORY eyalamirmusic/MakeASound
        GIT_TAG develop
        EXCLUDE_FROM_ALL YES
        OPTIONS
            "MAKEASOUND_BUILD_ALL OFF"
            "MAKEASOUND_BUILD_APPS OFF"
            "MAKEASOUND_BUILD_TESTS OFF"
            "MAKEASOUND_BUILD_EXAMPLES OFF"
            "MAKEASOUND_BUILD_PLUGIN OFF"
            "MAKEASOUND_BUILD_HOSTING OFF"
            "MAKEASOUND_BUILD_VALIDATOR OFF"
            "MAKEASOUND_BUILD_STRESSOR OFF"
            "MAKEASOUND_BUILD_AAX OFF"
            "MAKEASOUND_BUILD_CLAP OFF"
            "MAKEASOUND_INSTALL_PLUGINS OFF"
            "MAKEASOUND_BUILD_DEVICES ON"
            "MAKEASOUND_BUILD_MSAMPLER ON"
            "MAKEASOUND_BUILD_OGG_VORBIS ON"
            "MAKEASOUND_MIDI_BACKEND Null")
