####
# target/rust.cmake:
#
# Checks after each link that all Rust code of a binary with a Rust archive (see rust.cmake) is from that archive. Must be
# registered before target/install, so that a binary that fails is not installed.
####
include_guard()

function(rust_add_global_target TARGET)
endfunction(rust_add_global_target)

####
# Function `rust_add_module_target`:
#
# Adds the check to executables. Whether an executable has a Rust archive is known once the whole project is configured.
#
# - **MODULE:** name of the module
# - **TARGET:** name of target to produce
# - **SOURCES:** list of source file inputs
# - **DEPENDENCIES:** MOD_DEPS input from CMakeLists.txt
####
function(rust_add_module_target MODULE TARGET SOURCES DEPENDENCIES)
    get_target_property(MODULE_TYPE "${MODULE}" TYPE)
    get_target_property(CHECKED "${MODULE}" FPRIME_RUST_LINK_CHECKED)
    if (NOT MODULE_TYPE STREQUAL "EXECUTABLE" OR CHECKED OR NOT CMAKE_NM OR NOT CMAKE_AR)
        return()
    endif()
    set_target_properties("${MODULE}" PROPERTIES FPRIME_RUST_LINK_CHECKED TRUE)
    set(CHECK "${CMAKE_COMMAND}" "-DNM=${CMAKE_NM}" "-DAR=${CMAKE_AR}"
        "-DBINARY=$<TARGET_FILE:${MODULE}>"
        "-DARCHIVE=$<TARGET_FILE:$<TARGET_PROPERTY:${MODULE},FPRIME_RUST_ARCHIVE>>"
        -P "${FPRIME_FRAMEWORK_PATH}/cmake/rust/verify_link.cmake")
    add_custom_command(TARGET "${MODULE}" POST_BUILD
        COMMAND "$<$<BOOL:$<TARGET_PROPERTY:${MODULE},FPRIME_RUST_ARCHIVE>>:${CHECK}>"
        COMMAND_EXPAND_LISTS
        VERBATIM
    )
endfunction(rust_add_module_target)

function(rust_add_deployment_target MODULE TARGET SOURCES DEPENDENCIES FULL_DEPENDENCIES)
    rust_add_module_target("${MODULE}" "${TARGET}" "${SOURCES}" "${DEPENDENCIES}")
endfunction(rust_add_deployment_target)
