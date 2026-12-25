cmake_minimum_required(VERSION 3.20)
project(RimBreakersCore LANGUAGES CXX)

# Compile the portable production headers directly. The full match requires a host.
add_library(court_rules INTERFACE)
target_compile_features(court_rules INTERFACE cxx_std_20)
target_include_directories(court_rules INTERFACE Game/Source/T3Hoops)

add_executable(first_step examples/first_step.cpp)
target_link_libraries(first_step PRIVATE court_rules)

include(CTest)
if(BUILD_TESTING)
    find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
    add_executable(rule_tests tests/rules.cpp)
    target_link_libraries(rule_tests PRIVATE court_rules)
    foreach(rule IN ITEMS launch aim height layup)
        add_test(NAME rules.${rule} COMMAND rule_tests ${rule})
    endforeach()
    add_test(NAME data.roster COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tests/roster.py")
endif()
