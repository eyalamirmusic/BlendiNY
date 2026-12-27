include(CPM)

# Call after find_package(eacp), whose copy it uses.
CPMAddPackage(
        NAME EACPModels
        GITHUB_REPOSITORY eyalamirmusic/eacpmodels
        GIT_TAG main
        EXCLUDE_FROM_ALL YES
        OPTIONS
            "EACP_MODELS_ENABLE_EXAMPLES OFF"
            "EACP_MODELS_ENABLE_TESTS OFF")
