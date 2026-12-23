cmake_minimum_required(VERSION 3.15)

# Single source of truth for the version: the STRICTNUM_VERSION_* macros in
# strictnum.h.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/strictnum.h" _strictnum_version_lines
     REGEX "^#define STRICTNUM_VERSION_(MAJOR|MINOR|PATCH)[ \t]+[0-9]+")
foreach(_part MAJOR MINOR PATCH)
    set(_strictnum_${_part} "")
    foreach(_line IN LISTS _strictnum_version_lines)
        if(_line MATCHES "STRICTNUM_VERSION_${_part}[ \t]+([0-9]+)")
            set(_strictnum_${_part} "${CMAKE_MATCH_1}")
        endif()
    endforeach()
    if(_strictnum_${_part} STREQUAL "")
        message(FATAL_ERROR "strictnum: cannot read STRICTNUM_VERSION_${_part} from strictnum.h")
    endif()
endforeach()

project(strictnum
    VERSION ${_strictnum_MAJOR}.${_strictnum_MINOR}.${_strictnum_PATCH}
    LANGUAGES C)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

get_directory_property(_strictnum_is_subproject PARENT_DIRECTORY)
if(_strictnum_is_subproject)
    set(_strictnum_default_install OFF)
    set(_strictnum_default_tests OFF)
else()
    set(_strictnum_default_install ON)
    set(_strictnum_default_tests ON)
endif()
option(STRICTNUM_INSTALL "Install strictnum and its CMake package" ${_strictnum_default_install})
option(STRICTNUM_BUILD_TESTS "Build strictnum's CTest tests" ${_strictnum_default_tests})
# Follows STRICTNUM_BUILD_TESTS, so -DSTRICTNUM_BUILD_TESTS=OFF (as the Conan and
# vcpkg recipes use) also leaves the examples out.
option(STRICTNUM_BUILD_EXAMPLES "Build and test the shipped examples (examples/)" ${STRICTNUM_BUILD_TESTS})
option(STRICTNUM_BUILD_FFI
    "Build the optional extern-linkage library for language bindings (ffi/)" OFF)

# Header configuration macros as CMake options. They become INTERFACE compile
# definitions of the strictnum target, so every consumer of the target sees the
# same configuration (and an installed package carries it).
option(STRICTNUM_NO_64 "Define STRICTNUM_NO_64: omit the 64-bit API" OFF)
option(STRICTNUM_NO_STDINT "Define STRICTNUM_NO_STDINT: derive types from <limits.h>" OFF)
option(STRICTNUM_USE_LONG_LONG "Define STRICTNUM_USE_LONG_LONG (with NO_STDINT: long long for 64-bit)" OFF)
option(STRICTNUM_NO_NODISCARD "Define STRICTNUM_NO_NODISCARD: do not mark parsers as must-use" OFF)

add_library(strictnum INTERFACE)
add_library(strictnum::strictnum ALIAS strictnum)
target_include_directories(strictnum INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/strictnum>
)
foreach(_strictnum_macro NO_64 NO_STDINT USE_LONG_LONG NO_NODISCARD)
    if(STRICTNUM_${_strictnum_macro})
        target_compile_definitions(strictnum INTERFACE STRICTNUM_${_strictnum_macro})
    endif()
endforeach()

# Optional library with a stable C ABI for language bindings (ctypes, cffi,
# bindgen, cgo, ...). strictnum.h has internal linkage on purpose, so it cannot
# be called through an FFI; this compiles it once with exported entry points.
if(STRICTNUM_BUILD_FFI)
    add_library(strictnum_ffi ffi/strictnum_ffi.c)
    add_library(strictnum::ffi ALIAS strictnum_ffi)
    set_target_properties(strictnum_ffi PROPERTIES
        EXPORT_NAME ffi
        C_VISIBILITY_PRESET hidden
        C_STANDARD 99
        C_STANDARD_REQUIRED ON
        VERSION ${PROJECT_VERSION}
        SOVERSION ${PROJECT_VERSION_MAJOR})
    target_include_directories(strictnum_ffi PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/ffi>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/strictnum>)
    target_link_libraries(strictnum_ffi PRIVATE strictnum)
    target_compile_definitions(strictnum_ffi PRIVATE STRICTNUM_FFI_BUILD)
    if(BUILD_SHARED_LIBS)
        target_compile_definitions(strictnum_ffi PUBLIC STRICTNUM_FFI_SHARED)
    endif()
endif()

if(STRICTNUM_INSTALL)
    # The CMake package is architecture independent (header only), so it goes
    # under DATADIR, not LIBDIR: on Debian/Ubuntu multiarch systems LIBDIR is
    # an architecture-specific directory (for example lib/x86_64-linux-gnu),
    # and a -m32 consumer would not find a package installed there.
    set(_strictnum_cmake_dir "${CMAKE_INSTALL_DATADIR}/cmake/strictnum")

    install(TARGETS strictnum EXPORT strictnumTargets)
    # One installed copy, in a namespaced directory. Both `#include
    # "strictnum.h"` (through the CMake target or pkg-config) and
    # `#include <strictnum/strictnum.h>` (with the prefix include directory
    # on the search path) work.
    install(FILES strictnum.h DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/strictnum")
    if(STRICTNUM_BUILD_FFI)
        # The FFI library is architecture specific, so it is installed on its
        # own and is not part of the (architecture-independent) CMake package.
        install(TARGETS strictnum_ffi
            ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
            LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
            RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
        install(FILES ffi/strictnum_ffi.h
            DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/strictnum")
    endif()

    # Relocatable pkg-config file: express the prefix and the include
    # directory as paths relative to the installed .pc file and to the prefix,
    # so the file stays correct when the prefix is moved, copied, or staged
    # with DESTDIR. file(RELATIVE_PATH) works on the full paths, so this also
    # holds when GNUInstallDirs values are overridden to absolute paths.
    file(RELATIVE_PATH _strictnum_pc_to_prefix
        "${CMAKE_INSTALL_FULL_DATADIR}/pkgconfig" "${CMAKE_INSTALL_PREFIX}")
    file(RELATIVE_PATH _strictnum_prefix_to_include
        "${CMAKE_INSTALL_PREFIX}" "${CMAKE_INSTALL_FULL_INCLUDEDIR}")
    string(REGEX REPLACE "/+$" "" _strictnum_pc_to_prefix "${_strictnum_pc_to_prefix}")
    string(REGEX REPLACE "/+$" "" _strictnum_prefix_to_include "${_strictnum_prefix_to_include}")
    if(_strictnum_pc_to_prefix STREQUAL "")
        set(_strictnum_pc_to_prefix ".")
    endif()
    if(_strictnum_prefix_to_include STREQUAL "")
        set(_strictnum_prefix_to_include ".")
    endif()
    if(IS_ABSOLUTE "${_strictnum_pc_to_prefix}" OR
       IS_ABSOLUTE "${_strictnum_prefix_to_include}")
        # No relative path exists (for example, a different drive on
        # Windows). Fall back to absolute paths and say so.
        message(WARNING "strictnum: install directories share no common root; "
                        "strictnum.pc will not be relocatable")
        set(STRICTNUM_PC_PREFIX "${CMAKE_INSTALL_PREFIX}")
        set(STRICTNUM_PC_INCLUDEDIR "${CMAKE_INSTALL_FULL_INCLUDEDIR}")
    else()
        set(STRICTNUM_PC_PREFIX "\${pcfiledir}/${_strictnum_pc_to_prefix}")
        set(STRICTNUM_PC_INCLUDEDIR "\${prefix}/${_strictnum_prefix_to_include}")
    endif()
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/strictnum.pc.in"
        "${CMAKE_CURRENT_BINARY_DIR}/strictnum.pc" @ONLY)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/strictnum.pc"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/pkgconfig")

    install(EXPORT strictnumTargets
        FILE strictnumTargets.cmake
        NAMESPACE strictnum::
        DESTINATION "${_strictnum_cmake_dir}"
    )
    configure_package_config_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/strictnumConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/strictnumConfig.cmake"
        INSTALL_DESTINATION "${_strictnum_cmake_dir}"
    )
    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/strictnumConfigVersion.cmake"
        VERSION "${PROJECT_VERSION}"
        COMPATIBILITY SameMajorVersion
        ARCH_INDEPENDENT
    )
    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/strictnumConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/strictnumConfigVersion.cmake"
        DESTINATION "${_strictnum_cmake_dir}"
    )
endif()

if(STRICTNUM_BUILD_TESTS OR STRICTNUM_BUILD_EXAMPLES)
    enable_testing()
endif()
if(STRICTNUM_BUILD_TESTS)
    add_subdirectory(tests)
endif()
if(STRICTNUM_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
