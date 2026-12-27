include(CPM)

CPMAddPackage(
        NAME eacp
        GITHUB_REPOSITORY eyalamirmusic/eacp
        GIT_TAG develop
        EXCLUDE_FROM_ALL YES
        OPTIONS
            "EACP_BUILD_WEBVIEW OFF")
