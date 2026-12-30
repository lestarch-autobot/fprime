####
# 'TestRust' project:
#
# Executables linking Rust crates, used to test Rust archives. Options:
#
# - TEST_NO_STD_CLAIM: register the crate that uses the Rust standard library as NO_STD
# - TEST_ENVIRONMENT_CONFLICT: the two crates of TestRustUnified need different values of one environment variable
# - TEST_SECOND_LIBRARY: TestRustNoStd also links a Rust static library built outside of F Prime, with these rustc arguments
# - TEST_SECOND_STRIP: options to strip this library with
# - TEST_CRATE_TARGET: name for the target of one crate
# - TEST_GENERATOR: name of a CMake generator to pretend to use when the Rust archives are set up
####
cmake_minimum_required(VERSION 3.18)
project(TestRust VERSION 1.0.0 LANGUAGES C CXX)
# Libraries that are loaded at run time link the static implementations of F Prime
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include("${FPRIME_FRAMEWORK_PATH}/cmake/FPrime.cmake")
include("${FPRIME_FRAMEWORK_PATH}/cmake/FPrime-Code.cmake")

# A module whose crate uses the Rust standard library and calls back into the module
set(STD_CLAIM)
if (TEST_NO_STD_CLAIM)
    set(STD_CLAIM NO_STD)
endif()
register_fprime_rust_crate(TestRust_StdCrate
    CRATE "${CMAKE_CURRENT_LIST_DIR}/test_std"
    DEPENDS TestRust_StdModule
    ENVIRONMENT TEST_RUST_VALUE=5
    ${STD_CLAIM}
)
register_fprime_module(
        TestRust_StdModule
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/StdModule.cpp"
    HEADERS
        "${CMAKE_CURRENT_LIST_DIR}/TestRust.hpp"
    DEPENDS
        TestRust_StdCrate
        Fw_Types
)

# A module whose crate does not use the Rust standard library
set(VALUE 5)
if (TEST_ENVIRONMENT_CONFLICT)
    set(VALUE 6)
endif()
set(TEST_CRATE_TARGET TestRust_NoStdCrate CACHE STRING "Name for the target of a crate")
register_fprime_rust_crate("${TEST_CRATE_TARGET}"
    CRATE "${CMAKE_CURRENT_LIST_DIR}/test_no_std"
    ENVIRONMENT "TEST_RUST_VALUE=${VALUE}"
    NO_STD
)
register_fprime_module(
        TestRust_NoStdModule
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/NoStdModule.cpp"
    HEADERS
        "${CMAKE_CURRENT_LIST_DIR}/TestRust.hpp"
    DEPENDS
        TestRust_NoStdCrate
        Fw_Types
)

# Crates from three modules, one of which uses the standard library. A shared Svc_WasmSequencer cannot be linked without a
# topology, which defines what its ports call
set(TEST_UNIFIED_DEPENDS TestRust_StdModule TestRust_NoStdModule)
if (TARGET Svc_WasmSequencer AND NOT BUILD_SHARED_LIBS)
    list(APPEND TEST_UNIFIED_DEPENDS Svc_WasmSequencer)
endif()
register_fprime_deployment(
        TestRustUnified
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/Main.cpp"
    DEPENDS
        ${TEST_UNIFIED_DEPENDS}
)
target_compile_definitions(TestRustUnified PRIVATE TEST_STD TEST_NO_STD)

# A crate that does not use the standard library
register_fprime_executable(
        TestRustNoStd
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/Main.cpp"
    DEPENDS
        TestRust_NoStdModule
)
target_compile_definitions(TestRustNoStd PRIVATE TEST_NO_STD)

# No crate
register_fprime_executable(
        TestRustNone
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/Main.cpp"
    DEPENDS
        Fw_Types
)

# An executable CMake knows but F Prime does not. Its dependencies are conditional, and declared after it. The second does not apply
add_executable(TestRustPlain "${CMAKE_CURRENT_LIST_DIR}/Main.cpp")
target_compile_definitions(TestRustPlain PRIVATE TEST_STD)
fprime_target_implementations(TestRustPlain)
target_link_libraries(TestRustPlain PRIVATE
    "$<$<NOT:$<CONFIG:None>>:TestRust_Late>"
    "$<$<CONFIG:None>:TestRust_NoStdModule>"
)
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
    separate_arguments(SECOND_ARGUMENTS UNIX_COMMAND "${TEST_SECOND_LIBRARY}")
    # With link-time optimization the library hides its panic handler. The linker itself rejects two visible ones
    add_custom_command(
        OUTPUT "${SECOND_LIBRARY}"
        COMMAND rustc --crate-type staticlib -C panic=abort -C opt-level=3 -C lto ${SECOND_ARGUMENTS}
            -o "${SECOND_LIBRARY}" "${CMAKE_CURRENT_LIST_DIR}/second.rs"
        COMMAND "$<$<BOOL:${TEST_SECOND_STRIP}>:${CMAKE_STRIP};${TEST_SECOND_STRIP};${SECOND_LIBRARY}>"
        COMMAND_EXPAND_LISTS
        DEPENDS "${CMAKE_CURRENT_LIST_DIR}/second.rs"
    )
    target_sources(TestRustNoStd PRIVATE "${SECOND_LIBRARY}")
    target_compile_definitions(TestRustNoStd PRIVATE TEST_SECOND_LIBRARY)
    target_link_libraries(TestRustNoStd PRIVATE "${SECOND_LIBRARY}")
endif()

if (TEST_GENERATOR)
    set(CMAKE_GENERATOR "${TEST_GENERATOR}")
endif()
