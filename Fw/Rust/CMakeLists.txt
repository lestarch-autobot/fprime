####
# F Prime CMakeLists.txt:
#
# C++ side of every Rust archive, see docs/sdd.md. The build system links it with the archive: modules do not list it in
# DEPENDS.
####
register_fprime_module(
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/Panic.cpp"
    HEADERS
        "${CMAKE_CURRENT_LIST_DIR}/Panic.hpp"
    DEPENDS
        Fw_Logger
        Fw_Time
        Fw_Types
        Os
)

### Unit Tests ###

fprime_check_rust(FW_RUST_UNUSABLE "${CMAKE_CURRENT_LIST_DIR}/fprime_panic")
if (NOT BUILD_TESTING OR FW_RUST_UNUSABLE)
    return()
endif()

register_fprime_rust_crate(fprime_rust_test_no_std
    CRATE "${CMAKE_CURRENT_LIST_DIR}/test/ut/fprime_rust_test_no_std"
    NO_STD
)
register_fprime_rust_crate(fprime_rust_test_std
    CRATE "${CMAKE_CURRENT_LIST_DIR}/test/ut/fprime_rust_test_std"
)
foreach (VARIANT IN ITEMS no_std std)
    register_fprime_ut(
        "Fw_Rust_${VARIANT}_ut_exe"
        SOURCES
            "${CMAKE_CURRENT_LIST_DIR}/test/ut/PanicTest.cpp"
        DEPENDS
            "fprime_rust_test_${VARIANT}"
    )
endforeach()
# Absent when the unit tests of the framework are switched off
if (TARGET Fw_Rust_std_ut_exe)
    target_compile_definitions(Fw_Rust_std_ut_exe PRIVATE FW_RUST_TEST_STD)
endif()
