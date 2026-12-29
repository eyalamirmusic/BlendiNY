set(BLENDINY_APP_DIR ${PROJECT_SOURCE_DIR}/Apps/BlendiNY)

nano_add_executable(BlendiNYTests
        SOURCES
            CarBodyTests.cpp
            CarAmongPeopleTests.cpp
            CityContactTests.cpp
            CityControlsTests.cpp
            CityPeopleTests.cpp
            CitySidestepsTests.cpp
            CitySoundTests.cpp
            CityTrafficTests.cpp
            CreditsLayoutTests.cpp
            CreditsScreenTests.cpp
            DrivingAtLandmarksTests.cpp
            FlightKeysTests.cpp
            OptionsTests.cpp
            PlayerInTrafficTests.cpp
            PushedParkedCarsTests.cpp
            TightSpotsTests.cpp
            WalkersAtBridgesTests.cpp
            WalkersAtLandmarksTests.cpp
            WalkersAtTheArchTests.cpp
            WalkersAtTheMuseumTests.cpp
            ${BLENDINY_APP_DIR}/CarBody.cpp
            ${BLENDINY_APP_DIR}/CityControls.cpp
            ${BLENDINY_APP_DIR}/CityPeople.cpp
            ${BLENDINY_APP_DIR}/CitySound.cpp
            ${BLENDINY_APP_DIR}/CityTraffic.cpp
            ${BLENDINY_APP_DIR}/CreditsLayout.cpp
            ${BLENDINY_APP_DIR}/CreditsScreen.cpp
            ${BLENDINY_APP_DIR}/FlightKeys.cpp
            ${BLENDINY_APP_DIR}/HeldKeys.cpp
            ${BLENDINY_APP_DIR}/LoadedCity.cpp
            ${BLENDINY_APP_DIR}/MovedParkedCars.cpp
            ${BLENDINY_APP_DIR}/Options.cpp
            ${BLENDINY_APP_DIR}/Sight.cpp
            ${BLENDINY_APP_DIR}/StruckCars.cpp
            ${BLENDINY_APP_DIR}/TrafficBodies.cpp
        TARGETS
            blendiny-city
            blendiny-credits
            blendiny-pedestrians
            blendiny-shapes
            blendiny-sound-output
            blendiny-surroundings
            blendiny-traffic
            blendiny-view
            eacp-ui)

target_include_directories(BlendiNYTests PRIVATE ${BLENDINY_APP_DIR})

# Run by hand: it measures the time that the people take in each frame, and how often
# they touch.
add_executable(CityPeopleReport
        CityPeopleReport.cpp
        ${BLENDINY_APP_DIR}/CityPeople.cpp
        ${BLENDINY_APP_DIR}/LoadedCity.cpp
        ${BLENDINY_APP_DIR}/TrafficBodies.cpp)
target_link_libraries(CityPeopleReport PRIVATE
        blendiny-city
        blendiny-pedestrians
        blendiny-shapes
        blendiny-surroundings
        blendiny-traffic)
target_include_directories(CityPeopleReport PRIVATE ${BLENDINY_APP_DIR})
set_default_target_setting(CityPeopleReport)

# Run by hand: it takes minutes in debug.
add_executable(LongMidtownDrives
        LongMidtownDrives.cpp
        ${BLENDINY_APP_DIR}/CityTraffic.cpp
        ${BLENDINY_APP_DIR}/LoadedCity.cpp
        ${BLENDINY_APP_DIR}/MovedParkedCars.cpp
        ${BLENDINY_APP_DIR}/Sight.cpp
        ${BLENDINY_APP_DIR}/StruckCars.cpp
        ${BLENDINY_APP_DIR}/TrafficBodies.cpp)
target_link_libraries(LongMidtownDrives PRIVATE
        blendiny-city
        blendiny-pedestrians
        blendiny-shapes
        blendiny-surroundings
        blendiny-traffic
        blendiny-view
        NanoTest)
target_include_directories(LongMidtownDrives PRIVATE ${BLENDINY_APP_DIR})
set_default_target_setting(LongMidtownDrives)
