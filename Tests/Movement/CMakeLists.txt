nano_add_executable(MovementTests
        SOURCES
            BoardingTests.cpp
            BodyTests.cpp
            CarContactTests.cpp
            CarTests.cpp
            CollisionWorldTests.cpp
            FootprintsTests.cpp
            GroundLevelsTests.cpp
            ParkedBodiesTests.cpp
            ParkedCarTests.cpp
            PostsTests.cpp
            SohoWalkingTests.cpp
            StandingPlaceTests.cpp
            StreetDirectionTests.cpp
            StruckBodiesTests.cpp
            WalkerTests.cpp
        TARGETS blendiny-movement blendiny-shapes blendiny-traffic)
