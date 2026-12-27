include(CPM)

# Blendi's game, as data only: nothing in it is configured, built or run.
# Bump GIT_TAG to move to a newer commit.
CPMAddPackage(
        NAME BlendiManhattan
        GIT_REPOSITORY https://git.patch.gg/blendi/manhattan.git
        GIT_TAG 969d71baff53c2c0db6b106866eb46a4d65f6042
        DOWNLOAD_ONLY YES)
