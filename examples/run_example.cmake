# SPDX-License-Identifier: MIT
# Run one example and check its exit status and output. Used by CTest:
#   cmake -DEXE=<exe> [-DARG1= -DARG2= -DARG3=] [-DINPUT_FILE=<file>]
#         -DEXPECT_RC=<0|1|2> [-DEXPECT_STDOUT=<regex>] [-DEXPECT_STDERR=<regex>]
#         -P run_example.cmake
set(_args "")
foreach(_n ARG1 ARG2 ARG3)
    if(DEFINED ${_n})
        list(APPEND _args "${${_n}}")
    endif()
endforeach()
if(DEFINED INPUT_FILE)
    execute_process(COMMAND "${EXE}" ${_args} INPUT_FILE "${INPUT_FILE}"
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
else()
    execute_process(COMMAND "${EXE}" ${_args}
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
endif()
if(NOT "${_rc}" STREQUAL "${EXPECT_RC}")
    message(FATAL_ERROR "exit status ${_rc}, expected ${EXPECT_RC}\nstdout: ${_out}\nstderr: ${_err}")
endif()
if(DEFINED EXPECT_STDOUT AND NOT "${_out}" MATCHES "${EXPECT_STDOUT}")
    message(FATAL_ERROR "stdout does not match '${EXPECT_STDOUT}':\n${_out}")
endif()
if(DEFINED EXPECT_STDERR AND NOT "${_err}" MATCHES "${EXPECT_STDERR}")
    message(FATAL_ERROR "stderr does not match '${EXPECT_STDERR}':\n${_err}")
endif()
