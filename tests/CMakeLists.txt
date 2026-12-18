find_package(GTest CONFIG REQUIRED)

add_executable(streamer_common_tests
    protocol_test.cpp
    logger_test.cpp
    analysis_result_files_test.cpp
    analysis_envelope_test.cpp
    analysis_catalog_test.cpp
    analysis_catalog_scanner_test.cpp
    comparative_catalog_test.cpp
    comparative_catalog_scanner_test.cpp
    connection_limiter_test.cpp
    aux_filename_test.cpp
)

target_link_libraries(streamer_common_tests PRIVATE
    streamer_common
    streamer_catalog_scanner
    GTest::gtest
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(streamer_common_tests)
