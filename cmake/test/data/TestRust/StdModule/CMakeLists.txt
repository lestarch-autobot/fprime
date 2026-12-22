####
# A module whose crate uses the Rust standard library and calls back into the module.
####
set(STD_CLAIM)
if (TEST_NO_STD_CLAIM)
    set(STD_CLAIM NO_STD)
endif()
register_fprime_rust_crate(test_std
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
        "${CMAKE_CURRENT_LIST_DIR}/StdModule.hpp"
    DEPENDS
        test_std
        Fw_Types
)
