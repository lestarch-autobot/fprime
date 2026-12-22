####
# 'TestRust' project:
#
# Executables linking Rust crates, used to test Rust archives. Options:
#
# - TEST_NO_STD_CLAIM: register the crate that uses the Rust standard library as NO_STD
# - TEST_ENVIRONMENT_CONFLICT: the two crates of TestRustUnified need different values of one environment variable
# - TEST_SECOND_LIBRARY: TestRustNoStd also links a Rust static library built outside of F Prime
####
cmake_minimum_required(VERSION 3.18)
project(TestRust VERSION 1.0.0 LANGUAGES C CXX)
# Libraries that are loaded at run time link the static implementations of F Prime
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include("${FPRIME_FRAMEWORK_PATH}/cmake/FPrime.cmake")
include("${FPRIME_FRAMEWORK_PATH}/cmake/FPrime-Code.cmake")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/StdModule")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/NoStdModule")

set(TEST_UNIFIED_DEPENDS TestRust_StdModule TestRust_NoStdModule)
if (TARGET Svc_WasmSequencer)
    list(APPEND TEST_UNIFIED_DEPENDS Svc_WasmSequencer)
endif()

# Crates from three modules, one of which uses the standard library
register_fprime_deployment(
        TestRustUnified
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/Unified.cpp"
    DEPENDS
        ${TEST_UNIFIED_DEPENDS}
)

# A crate that does not use the standard library
register_fprime_executable(
        TestRustNoStd
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/NoStd.cpp"
    DEPENDS
        TestRust_NoStdModule
)

# No crate
register_fprime_executable(
        TestRustNone
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/None.cpp"
    DEPENDS
        Fw_Types
)

# An executable CMake knows but F Prime does not. Its dependency is declared after it
add_executable(TestRustPlain "${CMAKE_CURRENT_LIST_DIR}/Plain.cpp")
fprime_target_implementations(TestRustPlain)
target_link_libraries(TestRustPlain PRIVATE TestRust_Late)
add_library(TestRust_Late INTERFACE)
target_link_libraries(TestRust_Late INTERFACE TestRust_StdModule)

# Libraries that no executable links
if (BUILD_SHARED_LIBS)
    foreach (LIBRARY_TYPE IN ITEMS MODULE SHARED)
        add_library("TestRustLoaded${LIBRARY_TYPE}" "${LIBRARY_TYPE}" "${CMAKE_CURRENT_LIST_DIR}/Loaded.cpp")
        fprime_target_implementations("TestRustLoaded${LIBRARY_TYPE}")
        target_link_libraries("TestRustLoaded${LIBRARY_TYPE}" PRIVATE TestRust_StdModule)
    endforeach()
endif()

if (TEST_SECOND_LIBRARY)
    set(SECOND_LIBRARY "${CMAKE_CURRENT_BINARY_DIR}/libsecond.a")
    add_custom_command(
        OUTPUT "${SECOND_LIBRARY}"
        COMMAND rustc --crate-type staticlib -C panic=abort -C opt-level=3 -C lto -C codegen-units=1
            -o "${SECOND_LIBRARY}" "${CMAKE_CURRENT_LIST_DIR}/second.rs"
        DEPENDS "${CMAKE_CURRENT_LIST_DIR}/second.rs"
    )
    target_sources(TestRustNoStd PRIVATE "${SECOND_LIBRARY}")
    target_compile_definitions(TestRustNoStd PRIVATE TEST_SECOND_LIBRARY)
    target_link_libraries(TestRustNoStd PRIVATE "${SECOND_LIBRARY}")
endif()
