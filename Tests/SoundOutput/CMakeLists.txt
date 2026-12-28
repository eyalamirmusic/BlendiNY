nano_add_executable(SoundOutputTests
        SOURCES
            ClipCatalogueTests.cpp
            MixedSceneTests.cpp
            SpeakersTests.cpp
            WavFilesTests.cpp
        TARGETS blendiny-sound-output MakeASound::Files)
