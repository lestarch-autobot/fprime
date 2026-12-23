####
# F Prime CMakeLists.txt:
#
# SOURCES: list of source files (to be compiled)
# AUTOCODER_INPUTS: list of files to be passed to the autocoders
# DEPENDS: list of libraries that this module depends on
#
# More information in the F´ CMake API documentation:
# https://fprime.jpl.nasa.gov/latest/docs/reference/api/cmake/API/
#
####

set(FPRIME_SPACEWASM_DIR  "${CMAKE_CURRENT_LIST_DIR}/fprime_spacewasm")

# Without a usable Rust toolchain, the build goes on without this module
fprime_check_rust(_wasm_seq_rust_unusable "${FPRIME_SPACEWASM_DIR}")
if (_wasm_seq_rust_unusable)
    get_module_name("${CMAKE_CURRENT_LIST_DIR}")
    fprime_cmake_status("[rust] ${MODULE_NAME} disabled: ${_wasm_seq_rust_unusable}")
    append_list_property("${MODULE_NAME}" GLOBAL PROPERTY RESTRICTED_TARGETS)
    return()
endif()

get_property(_fp_cfg_dests GLOBAL PROPERTY FPRIME_CONFIG_DESTINATIONS)
set(WASM_SEQ_CONFIG_DIR "")
foreach(_dest IN LISTS _fp_cfg_dests)
    get_filename_component(_name "${_dest}" NAME)
    if(_name STREQUAL "WasmSequencerSpacewasmConfig.h")
        get_filename_component(WASM_SEQ_CONFIG_DIR "${_dest}" DIRECTORY)
        break()
    endif()
endforeach()
if(NOT WASM_SEQ_CONFIG_DIR)
    fprime_cmake_fatal_error("Could not find WasmSequencerSpacewasmConfig.h config directory")
endif()

register_fprime_rust_crate(Svc_WasmSequencer_spacewasm
    CRATE "${FPRIME_SPACEWASM_DIR}"
    NO_STD
    ENVIRONMENT "WASM_SEQ_CONFIG_DIR=${WASM_SEQ_CONFIG_DIR}"
)

register_fprime_library(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/WasmSequencer.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/WasmSequencer.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/WasmSequencerController.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/WasmSequencerInterpreter.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/WasmSequencerHelpers.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/WasmSequencerHost.cpp"
    DEPENDS
        Svc_WasmSequencer_spacewasm
        Utils_Types # Types::CircularBuffer
)

if(TARGET Svc_WasmSequencer)
    # Vendored cbindgen header (spacewasm.h) for `#include "spacewasm.h"`.
    target_include_directories(Svc_WasmSequencer PUBLIC
        "${CMAKE_CURRENT_LIST_DIR}/spacewasm_include")
endif()

### Unit Tests ###

register_fprime_ut(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/WasmSequencer.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/WasmSequencerTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/WasmSequencerTester.cpp"
    DEPENDS
        STest # For rules-based testing
        Fw_Test # For Test::UnitTestAssert (non-aborting FW_ASSERT hook)
    UT_AUTO_HELPERS
)

# Point the unit tests at the committed golden WebAssembly modules
# (Svc/WasmSequencer/test/wasm). Read directly from the source tree at runtime;
# no build-time copy is needed.
if(TARGET Svc_WasmSequencer_ut_exe)
    target_compile_definitions(Svc_WasmSequencer_ut_exe PRIVATE
        WASM_SEQ_ASSET_DIR="${CMAKE_CURRENT_LIST_DIR}/test/wasm")
endif()
