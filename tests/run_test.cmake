# Runs EXECUTABLE with INPUT on stdin and compares stdout with EXPECTED.
execute_process(
    COMMAND ${EXECUTABLE}
    INPUT_FILE ${INPUT}
    OUTPUT_VARIABLE actual
    RESULT_VARIABLE exit_code)

if(NOT exit_code EQUAL 0)
    message(FATAL_ERROR "Program exited with code ${exit_code}")
endif()

file(READ ${EXPECTED} expected)
string(REPLACE "\r\n" "\n" actual "${actual}")
string(REPLACE "\r\n" "\n" expected "${expected}")

if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "Output differs.\nExpected:\n${expected}\nActual:\n${actual}")
endif()
