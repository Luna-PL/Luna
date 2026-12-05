set(source "${LUNA_SOURCE_DIR}/tests/fixtures/effenv_one_shot.luna")
set(expected "10\n11\n12\n13\n14\n15\n16\n27\n20\n21\n22\n2\n31\n32\n33\n3\n40\n41\n42\n43\n50\n60\n65\n100\n62\n64\n66\n65\n125\n63\n65\n67\n300\n70\n71")

function(check_execution mode expected_output)
    execute_process(
        COMMAND ${ARGN}
        RESULT_VARIABLE status
        OUTPUT_VARIABLE output
        ERROR_VARIABLE errors
    )
    string(REPLACE "\r\n" "\n" output "${output}")
    string(STRIP "${output}" output)
    if(NOT status EQUAL 0 OR NOT output STREQUAL expected_output OR NOT errors STREQUAL "")
        message(FATAL_ERROR
            "EffEnv ${mode} failed with status ${status}.\nExpected:\n${expected_output}\n"
            "Actual:\n${output}\n${errors}")
    endif()
endfunction()

check_execution("JIT" "${expected}\nProgram exited with code: 0"
    "${LUNA_EXECUTABLE}" run "${source}")

include("${LUNA_SOURCE_DIR}/tests/aot_package_fixture.cmake")
luna_stage_aot_application("${source}" "effenv_one_shot")
execute_process(
    COMMAND "${LUNA_EXECUTABLE}" build "${LUNA_AOT_PACKAGE_DIR}" -O2
    RESULT_VARIABLE status
    OUTPUT_VARIABLE output
    ERROR_VARIABLE errors
)
if(NOT status EQUAL 0 OR NOT EXISTS "${LUNA_AOT_EXECUTABLE_PATH}")
    message(FATAL_ERROR "EffEnv AOT build failed with status ${status}:\n${output}\n${errors}")
endif()
check_execution("AOT" "${expected}" "${LUNA_AOT_EXECUTABLE_PATH}")

execute_process(
    COMMAND "${LUNA_EXECUTABLE}" build "${LUNA_AOT_PACKAGE_DIR}" -t moon
            -o "${CMAKE_CURRENT_BINARY_DIR}/effenv_one_shot.moon"
    RESULT_VARIABLE status
    OUTPUT_VARIABLE output
    ERROR_VARIABLE errors
)
if(status EQUAL 0 OR NOT errors MATCHES "cannot encode one-shot closures")
    message(FATAL_ERROR "Legacy Moon Container accepted an EffEnv continuation:\n${output}\n${errors}")
endif()
