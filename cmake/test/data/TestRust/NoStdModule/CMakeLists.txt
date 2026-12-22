####
# A module whose crate does not use the Rust standard library. The crate's directory has the name of its target.
####
set(VALUE 5)
if (TEST_ENVIRONMENT_CONFLICT)
    set(VALUE 6)
endif()
register_fprime_rust_crate(test_no_std
    CRATE "${CMAKE_CURRENT_LIST_DIR}/test_no_std"
    ENVIRONMENT "TEST_RUST_VALUE=${VALUE}"
    NO_STD
)
register_fprime_module(
        TestRust_NoStdModule
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/NoStdModule.cpp"
    HEADERS
        "${CMAKE_CURRENT_LIST_DIR}/NoStdModule.hpp"
    DEPENDS
        test_no_std
        Fw_Types
)
