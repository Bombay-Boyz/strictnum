# One consumer, three integration modes, identical source and target name:
#   -DSTRICTNUM_CONSUMER_MODE=package         find_package(strictnum CONFIG)
#   -DSTRICTNUM_CONSUMER_MODE=fetchcontent    FetchContent_MakeAvailable
#   -DSTRICTNUM_CONSUMER_MODE=subdirectory    add_subdirectory
# For fetchcontent and subdirectory, STRICTNUM_SOURCE_DIR names a source tree
# (fetchcontent additionally accepts STRICTNUM_GIT_REPOSITORY/STRICTNUM_GIT_TAG
# to exercise a real git fetch instead of a local source directory).
cmake_minimum_required(VERSION 3.15)
project(strictnum_consumer_smoke LANGUAGES C)

# C++ is exercised when a C++ compiler exists. STRICTNUM_CONSUMER_C_ONLY
# skips it (used for -m32 checks, where a 32-bit libstdc++ may be absent).
option(STRICTNUM_CONSUMER_C_ONLY "Build only the C consumer" OFF)
if(NOT STRICTNUM_CONSUMER_C_ONLY)
    include(CheckLanguage)
    check_language(CXX)
    if(CMAKE_CXX_COMPILER)
        enable_language(CXX)
    endif()
endif()

set(STRICTNUM_CONSUMER_MODE "package" CACHE STRING "package|fetchcontent|subdirectory")

if(STRICTNUM_CONSUMER_MODE STREQUAL "package")
    find_package(strictnum 1 CONFIG REQUIRED)
elseif(STRICTNUM_CONSUMER_MODE STREQUAL "fetchcontent")
    include(FetchContent)
    if(STRICTNUM_GIT_REPOSITORY)
        FetchContent_Declare(strictnum
            GIT_REPOSITORY "${STRICTNUM_GIT_REPOSITORY}"
            GIT_TAG        "${STRICTNUM_GIT_TAG}")
    else()
        FetchContent_Declare(strictnum SOURCE_DIR "${STRICTNUM_SOURCE_DIR}")
    endif()
    FetchContent_MakeAvailable(strictnum)
elseif(STRICTNUM_CONSUMER_MODE STREQUAL "subdirectory")
    add_subdirectory("${STRICTNUM_SOURCE_DIR}" strictnum-build)
else()
    message(FATAL_ERROR "unknown STRICTNUM_CONSUMER_MODE '${STRICTNUM_CONSUMER_MODE}'")
endif()

if(NOT TARGET strictnum::strictnum)
    message(FATAL_ERROR "strictnum::strictnum is not available in mode ${STRICTNUM_CONSUMER_MODE}")
endif()

# Report where the target points so the driver script can check it.
get_target_property(_inc strictnum::strictnum INTERFACE_INCLUDE_DIRECTORIES)
message(STATUS "STRICTNUM_INTERFACE_INCLUDES=${_inc}")

add_executable(strictnum_consumer main.c)
target_link_libraries(strictnum_consumer PRIVATE strictnum::strictnum)

if(CMAKE_CXX_COMPILER)
    add_executable(strictnum_consumer_cxx main.cpp)
    target_link_libraries(strictnum_consumer_cxx PRIVATE strictnum::strictnum)
endif()

enable_testing()
add_test(NAME consumer_c COMMAND strictnum_consumer)
if(CMAKE_CXX_COMPILER)
    add_test(NAME consumer_cxx COMMAND strictnum_consumer_cxx)
endif()
