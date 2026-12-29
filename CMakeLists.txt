cmake_minimum_required(VERSION 3.31)

project(BlendiNY VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

if (APPLE)
    enable_language(OBJCXX)
    set(CMAKE_XCODE_ATTRIBUTE_CLANG_LINK_OBJC_RUNTIME NO)
endif ()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/CMake")

option(BLENDINY_ENABLE_TESTS "Enable Tests for BlendiNY" ${PROJECT_IS_TOP_LEVEL})

# eacp before the libraries that share its copy, and its setup before any target.
find_package(eacp REQUIRED)

if (PROJECT_IS_TOP_LEVEL)
    eacp_default_setup()
endif ()

find_package(MakeASound REQUIRED)
find_package(EACPModels REQUIRED)
find_package(BlendiManhattan REQUIRED)
find_package(libwebp REQUIRED)

add_subdirectory(Lib)

if (EACP_HAS_GPU)
    add_subdirectory(Apps)
endif ()

if (BLENDINY_ENABLE_TESTS)
    enable_testing()
    add_subdirectory(Tests)
endif ()
