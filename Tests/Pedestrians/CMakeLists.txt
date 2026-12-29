nano_add_executable(PedestriansTests
        SOURCES
            CityRoutesTests.cpp
            CrossingSoakTests.cpp
            CrossingWalkersTests.cpp
            CrossingsTests.cpp
            CrowdDensityTests.cpp
            PersonPoseTests.cpp
            PersonShapeTests.cpp
            PushedPeopleTests.cpp
            RecordedStrideTests.cpp
            SidewalkRoutesTests.cpp
            SohoLoopsTests.cpp
            StepsAsideTests.cpp
            WalkerAppearanceTests.cpp
        TARGETS blendiny-city blendiny-pedestrians)

# Run by hand: it counts why crosswalks have no paths, lists SoHo's, and measures times.
add_executable(CrossingsReport CrossingsReport.cpp)
target_link_libraries(CrossingsReport
        PRIVATE blendiny-city blendiny-pedestrians NanoTest)
set_default_target_setting(CrossingsReport)

# Run by hand: it plays the traffic with the people at the crosswalks, with and without
# yielding, counts who is touched and what is blocked, and measures times.
add_executable(CrossingTrafficReport CrossingTrafficReport.cpp)
target_link_libraries(CrossingTrafficReport
        PRIVATE blendiny-city blendiny-pedestrians NanoTest)
set_default_target_setting(CrossingTrafficReport)

# Run by hand: it watches people cross all over the city.
add_executable(CrossingWalkersReport CrossingWalkersReport.cpp)
target_link_libraries(CrossingWalkersReport
        PRIVATE blendiny-city blendiny-pedestrians NanoTest)
set_default_target_setting(CrossingWalkersReport)

# Run by hand: it measures the time to pose people and how far they bob.
add_executable(PersonPoseReport PersonPoseReport.cpp)
target_link_libraries(PersonPoseReport PRIVATE blendiny-pedestrians)
set_default_target_setting(PersonPoseReport)

# Run by hand: it lists the seams between the city's sections and measures times.
add_executable(SidewalkRoutesReport SidewalkRoutesReport.cpp)
target_link_libraries(SidewalkRoutesReport PRIVATE blendiny-pedestrians NanoTest)
set_default_target_setting(SidewalkRoutesReport)

# Run by hand: it lists the posts that SoHo's walkers pass closely.
add_executable(SohoLoopsReport SohoLoopsReport.cpp)
target_link_libraries(SohoLoopsReport
        PRIVATE blendiny-city blendiny-pedestrians NanoTest)
set_default_target_setting(SohoLoopsReport)
