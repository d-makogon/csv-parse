cmake_minimum_required(VERSION 3.16)

project(csv_parser VERSION 1.0.0 LANGUAGES CXX)

add_library(csv_parser INTERFACE)
add_library(csv_parser::csv_parser ALIAS csv_parser)

target_compile_features(csv_parser INTERFACE cxx_std_17)
target_include_directories(csv_parser INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

option(CSV_PARSER_BUILD_EXAMPLES "Build CSV parser examples" ON)

if(CSV_PARSER_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

option(CSV_PARSER_BUILD_TESTS "Build the CSV parser test suite" ON)

if(CSV_PARSER_BUILD_TESTS)
    include(CTest)
    include(FetchContent)

    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
        DOWNLOAD_EXTRACT_TIMESTAMP true
    )
    FetchContent_MakeAvailable(googletest)

    add_executable(csv_parser_tests tests/csv_parser_tests.cpp)
    target_link_libraries(csv_parser_tests PRIVATE csv_parser gtest_main)

    include(GoogleTest)
    gtest_discover_tests(csv_parser_tests)
endif()
