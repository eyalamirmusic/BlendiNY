nano_add_executable(TrafficTests
        SOURCES
            ActiveRoadsTests.cpp
            CityJunctionsTests.cpp
            CityRoadsTests.cpp
            CornersTests.cpp
            CrossingInUseTests.cpp
            CrossingsTests.cpp
            DispatchTests.cpp
            FleetTests.cpp
            FollowingTests.cpp
            JunctionsTests.cpp
            MergesTests.cpp
            PlayerCarTests.cpp
            RoadGraphTests.cpp
            SignalPhaseTests.cpp
            SohoTrafficTests.cpp
            TrafficSoakTests.cpp
            VehicleKindsTests.cpp
            VehicleTests.cpp
        TARGETS blendiny-traffic)

# Run by hand: it takes minutes.
add_executable(LongTrafficSoak LongTrafficSoak.cpp)
target_link_libraries(LongTrafficSoak PRIVATE blendiny-traffic NanoTest)
set_default_target_setting(LongTrafficSoak)
