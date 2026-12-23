# CTest suite. Each test is one executable built against the strictnum target.
function(strictnum_test name)
    cmake_parse_arguments(T "" "" "SOURCES;DEFINES;OPTIONS;ARGS" ${ARGN})
    add_executable(strictnum_${name} ${T_SOURCES})
    target_link_libraries(strictnum_${name} PRIVATE strictnum::strictnum)
    if(T_DEFINES)
        target_compile_definitions(strictnum_${name} PRIVATE ${T_DEFINES})
    endif()
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(strictnum_${name} PRIVATE -Wall -Wextra -Wpedantic ${T_OPTIONS})
    elseif(MSVC)
        target_compile_options(strictnum_${name} PRIVATE /W4)
    endif()
    add_test(NAME strictnum.${name} COMMAND strictnum_${name} ${T_ARGS})
endfunction()

strictnum_test(core SOURCES test_strictnum.c)
strictnum_test(core_no64 SOURCES test_strictnum.c DEFINES STRICTNUM_NO_64)
strictnum_test(portable SOURCES test_portable.c)
strictnum_test(portable_no_stdint_no64 SOURCES test_portable.c
    DEFINES STRICTNUM_NO_STDINT STRICTNUM_NO_64)
strictnum_test(digit_fallback SOURCES test_portable.c
    DEFINES STRICTNUM_TEST_FORCE_NONASCII_DIGITS)
strictnum_test(hygiene SOURCES header_hygiene.c)
strictnum_test(extended SOURCES test_extended.c)
strictnum_test(extended_no64 SOURCES test_extended.c DEFINES STRICTNUM_NO_64)
strictnum_test(extended_no_stdint_no64 SOURCES test_extended.c
    DEFINES STRICTNUM_NO_STDINT STRICTNUM_NO_64)

# Language-neutral semantic vectors, run through every public entry point.
set(STRICTNUM_VECTORS "${CMAKE_CURRENT_SOURCE_DIR}/vectors/strictnum-vectors-v1.csv")
strictnum_test(vectors SOURCES test_vectors.c ARGS "${STRICTNUM_VECTORS}")
strictnum_test(vectors_no64 SOURCES test_vectors.c DEFINES STRICTNUM_NO_64
    ARGS "${STRICTNUM_VECTORS}")
strictnum_test(vectors_no_stdint_no64 SOURCES test_vectors.c
    DEFINES STRICTNUM_NO_STDINT STRICTNUM_NO_64 ARGS "${STRICTNUM_VECTORS}")
strictnum_test(multi_tu
    SOURCES multi_tu/first.c multi_tu/second.c multi_tu/main.c)

# Not built with -Wpedantic: this test deliberately defines SN_API itself.
add_executable(strictnum_namespace test_header_namespace.c)
target_link_libraries(strictnum_namespace PRIVATE strictnum::strictnum)
add_test(NAME strictnum.namespace COMMAND strictnum_namespace)

if(STRICTNUM_BUILD_FFI)
    add_executable(strictnum_ffi_test test_ffi.c)
    target_link_libraries(strictnum_ffi_test PRIVATE strictnum::ffi)
    add_test(NAME strictnum.ffi COMMAND strictnum_ffi_test)
endif()
