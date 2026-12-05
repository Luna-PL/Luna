# JIT must resolve Luna runtime helpers from its explicit ORC symbol table,
# while preserving the pay-only-for-used kernel entry boundary.

if(NOT DEFINED LUNA_EXECUTABLE OR NOT EXISTS "${LUNA_EXECUTABLE}")
    message(FATAL_ERROR "LUNA_EXECUTABLE must point at the built luna binary")
endif()
if(NOT DEFINED LUNA_SOURCE_DIR)
    message(FATAL_ERROR "LUNA_SOURCE_DIR must point at the source tree")
endif()

set(cpu_source "${LUNA_SOURCE_DIR}/tests/fixtures/jit_aot_parity.luna")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env LUNA_GPU_BACKEND=invalid-backend
            "${LUNA_EXECUTABLE}" run "${cpu_source}" -O2
    RESULT_VARIABLE cpu_result
    OUTPUT_VARIABLE cpu_output
    ERROR_VARIABLE cpu_error
)
string(FIND "${cpu_output}" "Program exited with code: ${cpu_result}" cpu_exit)
string(FIND "${cpu_output}\n${cpu_error}" "GPU backend initialization failed" cpu_gpu_error)
if(cpu_exit EQUAL -1 OR NOT cpu_gpu_error EQUAL -1)
    message(FATAL_ERROR
        "CPU-only JIT unexpectedly paid a GPU runtime-entry cost.\n"
        "Result: ${cpu_result}\nOutput:\n${cpu_output}\n${cpu_error}")
endif()

# Exercise the new layout-aware host allocator symbols through ORC as well as
# the AOT cleanup test. This is especially important on MinGW, where ambient
# executable exports are not a reliable JIT symbol source.
set(allocator_source "${LUNA_SOURCE_DIR}/tests/fixtures/ownership_return_cleanup.luna")
execute_process(
    COMMAND "${LUNA_EXECUTABLE}" run "${allocator_source}" -O2
    RESULT_VARIABLE allocator_result
    OUTPUT_VARIABLE allocator_output
    ERROR_VARIABLE allocator_error
)
string(FIND "${allocator_output}" "Program exited with code: 0" allocator_exit)
if(NOT allocator_result EQUAL 0 OR allocator_exit EQUAL -1)
    message(FATAL_ERROR
        "JIT could not resolve or execute rt_alloc/rt_dealloc.\n"
        "Result: ${allocator_result}\nOutput:\n${allocator_output}\n${allocator_error}")
endif()

if(WIN32)
    # At -O0 the local array forces a frame larger than the stack probe
    # threshold. ORC must resolve the compiler-inserted MinGW helper.
    set(probe_source "${CMAKE_CURRENT_BINARY_DIR}/jit_stack_probe.luna")
    string(REPEAT "7," 1039 probe_elements)
    file(WRITE "${probe_source}"
        "fn main() -> i32 { let values = [${probe_elements}42]; print(values[1039]); return 0; }\n")
    execute_process(
        COMMAND "${LUNA_EXECUTABLE}" run "${probe_source}" -O0
        RESULT_VARIABLE probe_result
        OUTPUT_VARIABLE probe_output
        ERROR_VARIABLE probe_error
    )
    if(NOT probe_result EQUAL 0 OR NOT probe_output MATCHES "42" OR
       NOT probe_error STREQUAL "")
        message(FATAL_ERROR
            "Large-frame JIT failed with status ${probe_result}.\n${probe_output}${probe_error}")
    endif()
endif()

set(kernel_source "${LUNA_SOURCE_DIR}/examples/heterogeneous.luna")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env LUNA_GPU_BACKEND=sim
            "${LUNA_EXECUTABLE}" run "${kernel_source}" -O2
    RESULT_VARIABLE sim_result
    OUTPUT_VARIABLE sim_output
    ERROR_VARIABLE sim_error
)
string(FIND "${sim_output}" "42" sim_value)
string(FIND "${sim_output}" "Program exited with code: 0" sim_exit)
if(NOT sim_result EQUAL 0 OR sim_value EQUAL -1 OR sim_exit EQUAL -1)
    message(FATAL_ERROR
        "JIT could not resolve or execute the explicit GPU runtime symbols.\n"
        "Result: ${sim_result}\nOutput:\n${sim_output}\n${sim_error}")
endif()

execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env LUNA_GPU_BACKEND=invalid-backend
            "${LUNA_EXECUTABLE}" run "${kernel_source}" -O2
    RESULT_VARIABLE invalid_result
    OUTPUT_VARIABLE invalid_output
    ERROR_VARIABLE invalid_error
)
string(FIND "${invalid_output}\n${invalid_error}"
       "GPU backend initialization failed for 'invalid-backend'" invalid_boundary)
if(NOT invalid_result EQUAL 1 OR invalid_boundary EQUAL -1)
    message(FATAL_ERROR
        "Kernel JIT did not preserve its runtime initialization boundary.\n"
        "Result: ${invalid_result}\nOutput:\n${invalid_output}\n${invalid_error}")
endif()
