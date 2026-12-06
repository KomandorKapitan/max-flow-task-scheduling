cmake_minimum_required(VERSION 3.16)
project(max-flow-task-scheduling LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(scheduler main.cpp)

if(MSVC)
    target_compile_options(scheduler PRIVATE /W4)
else()
    target_compile_options(scheduler PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()

# Each test feeds tests/<name>.in to the program and compares its output
# with tests/<name>.expected.
foreach(test_name
        two_departments_summary
        two_departments_schedule
        rerouting_summary
        rerouting_schedule
        no_solution
        random_small_summary
        random_small_schedule)
    add_test(
        NAME ${test_name}
        COMMAND ${CMAKE_COMMAND}
            -DEXECUTABLE=$<TARGET_FILE:scheduler>
            -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/tests/${test_name}.in
            -DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/tests/${test_name}.expected
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_test.cmake)
endforeach()
