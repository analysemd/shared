# Buildable two ways: standalone (this file is the top-level
# CMakeLists.txt someone just ran `cmake -S .` against -- no ancestor
# project() has run yet) or as Sender's/Receiver's own sibling-cloned
# "common/" subdirectory (added via that repo's own top-level
# add_subdirectory(common), which already called project() first). The
# PROJECT_NAME check tells the two cases apart: CMake sets it the moment
# any project() call runs, in any scope, so by the time this file is
# reached as a subdirectory, the including repo's own top-level call has
# already set it.
if(NOT DEFINED PROJECT_NAME)
    cmake_minimum_required(VERSION 3.14)
    project(StreamerCore LANGUAGES CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
    enable_testing()
endif()

find_package(Protobuf CONFIG REQUIRED)
find_package(Boost REQUIRED COMPONENTS asio)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(Python3 COMPONENTS Interpreter REQUIRED)

# Turns every Receiver/src/analysis/python_runtime/<id>/catalog.py into
# analysis_catalog_generated.cpp, the same way protobuf_generate turns
# .proto files into .pb.cc below: a new analysis directory needs no
# hand-written common/analysis_catalog.cpp entry, just a rebuild.
#
# CONFIGURE_DEPENDS makes the build system re-check this glob on every
# build, not just at the last configure. Without it, a catalog.py added
# after the first configure is never picked up (its containing directory
# didn't exist yet when this glob first ran, so it was never part of the
# recorded dependency list), silently linking an incomplete catalog until
# someone happens to reconfigure by hand.
set(ANALYSIS_CATALOG_PYTHON_RUNTIME_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../Receiver/src/analysis/python_runtime)
file(GLOB ANALYSIS_CATALOG_SOURCE_FILES CONFIGURE_DEPENDS ${ANALYSIS_CATALOG_PYTHON_RUNTIME_DIR}/*/catalog.py)

# The pairwise-comparison sibling of the above (see SIMBOLS_DESIGN.md).
# No build-time codegen step exists for this one: nothing in SenderGui
# ever needs a compiled-in comparative-catalog snapshot, so there is
# nothing for a step like the one above to produce. Only the live
# scanner (streamer_catalog_scanner, below) ever reads this directory.
set(COMPARATIVE_RUNTIME_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../Receiver/src/analysis/comparative_runtime)
set(ANALYSIS_CATALOG_GENERATED_CPP ${CMAKE_CURRENT_BINARY_DIR}/analysis_catalog_generated.cpp)
add_custom_command(
    OUTPUT ${ANALYSIS_CATALOG_GENERATED_CPP}
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/generate_analysis_catalog.py
            ${ANALYSIS_CATALOG_PYTHON_RUNTIME_DIR} ${ANALYSIS_CATALOG_GENERATED_CPP}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/generate_analysis_catalog.py ${ANALYSIS_CATALOG_SOURCE_FILES}
    COMMENT "Generating analysis catalog from python_runtime/*/catalog.py"
)

add_library(streamer_common
    protocol.proto
    auth_protocol.proto
    aux_filename.cpp
    logger.cpp
    analysis_result_files.cpp
    analysis_envelope.cpp
    analysis_catalog.cpp
    comparative_catalog.cpp
    ${ANALYSIS_CATALOG_GENERATED_CPP}
)

target_link_libraries(streamer_common PUBLIC protobuf::libprotobuf Boost::asio nlohmann_json::nlohmann_json)
target_include_directories(streamer_common PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
)
target_compile_features(streamer_common PUBLIC cxx_std_17)

protobuf_generate(
    TARGET streamer_common
    LANGUAGE cpp
)

# The live-reload half of the catalog: Receiver and Web link this to
# rescan python_runtime/*/catalog.py at their own startup and on a
# SIGHUP-triggered admin reload, with no rebuild needed for a new
# analysis directory to take effect (see analysis_catalog_scanner.hpp's
# own comment). A separate target from streamer_common, not folded into
# it: Sender/SenderGui never link this target, so they never pull in
# Boost::process for a capability they must never use (see that header
# comment for why).
find_package(Boost REQUIRED COMPONENTS process)
add_library(streamer_catalog_scanner
    analysis_catalog_scanner.cpp
    comparative_catalog_scanner.cpp
)
target_link_libraries(streamer_catalog_scanner PRIVATE streamer_common Boost::process)
target_compile_features(streamer_catalog_scanner PRIVATE cxx_std_17)
# Only generate_analysis_catalog.py's --json mode is needed here, which
# uses nothing beyond Python3's own standard library (ast/json/pathlib).
# This is deliberately not STREAMER_VENV_PYTHON (Receiver's analysis
# venv, with MDAnalysis/numpy/etc., irrelevant to parsing a catalog.py),
# so Web (which has no venv of its own) can link this too. The same
# Python3 interpreter also runs generate_comparative_catalog.py below,
# for the same reason.
target_compile_definitions(streamer_catalog_scanner PRIVATE
    STREAMER_CATALOG_SCAN_PYTHON="${Python3_EXECUTABLE}"
    STREAMER_CATALOG_SCAN_SCRIPT="${CMAKE_CURRENT_SOURCE_DIR}/generate_analysis_catalog.py"
    STREAMER_PYTHON_RUNTIME_DIR="${ANALYSIS_CATALOG_PYTHON_RUNTIME_DIR}"
    STREAMER_COMPARATIVE_CATALOG_SCAN_SCRIPT="${CMAKE_CURRENT_SOURCE_DIR}/generate_comparative_catalog.py"
    STREAMER_COMPARATIVE_RUNTIME_DIR="${COMPARATIVE_RUNTIME_DIR}"
)

add_subdirectory(tests)
