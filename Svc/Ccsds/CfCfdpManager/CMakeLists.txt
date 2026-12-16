####
# F Prime CMakeLists.txt:
#
# SOURCES: list of source files (to be compiled)
# AUTOCODER_INPUTS: list of files to be passed to the autocoders
# DEPENDS: list of libraries that this module depends on
#
# The files under cf/ are the NASA cFS CF engine at tag v7.0.2-rc2-oss, byte-identical to the
# tag (cf/SHA256SUMS). They are compiled as C with the definitions below and are never edited.
####
set(CF_ENGINE_DIR "${CMAKE_CURRENT_LIST_DIR}/cf/fsw/src")
set(CF_ENGINE_SOURCES
    "${CF_ENGINE_DIR}/cf_cfdp.c"
    "${CF_ENGINE_DIR}/cf_cfdp_dispatch.c"
    "${CF_ENGINE_DIR}/cf_cfdp_r.c"
    "${CF_ENGINE_DIR}/cf_cfdp_s.c"
    "${CF_ENGINE_DIR}/cf_chunk.c"
    "${CF_ENGINE_DIR}/cf_clist.c"
    "${CF_ENGINE_DIR}/cf_codec.c"
    "${CF_ENGINE_DIR}/cf_crc.c"
    "${CF_ENGINE_DIR}/cf_timer.c"
    "${CF_ENGINE_DIR}/cf_utils.c"
)

# Parameter defaults with one element per channel: project configuration, overridden with NumChannels
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/config/CfCfdpManagerConfig")

register_fprime_library(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/CfCfdpManager.fpp"
        "${CMAKE_CURRENT_LIST_DIR}/Types.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/CfCfdpManager.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/EngineEventArgs.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/EngineEventDispatch.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/Shim/CfShim.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/Shim/CfBridge.c"
        ${CF_ENGINE_SOURCES}
    DEPENDS
        Svc_Ccsds_CfdpManager_Types
        Svc_Ccsds_CfCfdpManager_config_CfCfdpManagerConfig
        Os
)

# The vendored engine tree is checked against cf/SHA256SUMS in every build of the module, before anything of
# it is compiled: a file changed in, removed from or added to cf/ fails the build
add_custom_target(Svc_Ccsds_CfCfdpManager_cf_vendor_check
    COMMAND "${CMAKE_COMMAND}" "-DCF_DIR=${CMAKE_CURRENT_LIST_DIR}/cf" -P "${CMAKE_CURRENT_LIST_DIR}/VendorCheck.cmake"
    COMMENT "Checking the vendored CF engine tree against cf/SHA256SUMS"
    VERBATIM
)
if (TARGET Svc_Ccsds_CfCfdpManager)
    add_dependencies(Svc_Ccsds_CfCfdpManager Svc_Ccsds_CfCfdpManager_cf_vendor_check)
endif()

# The engine reaches its state through the one name CF_AppData; redirect it to the allocator's
# storage. CF_DEBUG_BUILD enables CF_Assert, which Shim/assert.h maps to FW_CASSERT.
set(CF_ENGINE_DEFINITIONS "CF_AppData=(*CfBridge_AppData())" CF_DEBUG_BUILD)
# Shim/ comes first so that its cfe.h, assert.h and cf_*.h configuration headers are the ones
# the engine includes by name. A file of one of those names beside the including engine file would be
# read first; the vendor check refuses a file that cf/SHA256SUMS does not list.
set(CF_ENGINE_INCLUDES
    "${CMAKE_CURRENT_LIST_DIR}/Shim"
    "${CF_ENGINE_DIR}"
    "${CMAKE_CURRENT_LIST_DIR}/cf/fsw/inc"
    "${CMAKE_CURRENT_LIST_DIR}/cf/config"
)
# Only the C sources see the engine's include path and definitions: the C++ sources of the module
# keep the system <assert.h>.
set(CF_C_SOURCES ${CF_ENGINE_SOURCES} "${CMAKE_CURRENT_LIST_DIR}/Shim/CfBridge.c")
set_source_files_properties(
    ${CF_C_SOURCES}
    PROPERTIES
        COMPILE_DEFINITIONS "${CF_ENGINE_DEFINITIONS}"
        INCLUDE_DIRECTORIES "${CF_ENGINE_INCLUDES}"
)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    # The CF_, CFE_ and OS_ names of the engine and the shim are not exported from a shared object
    set(CF_VISIBILITY -fvisibility=hidden)
    # The engine files may not be edited, so the warning classes they raise under the project
    # flags are turned off for them alone; any other diagnostic still stops the build.
    set(CF_ENGINE_WARNINGS -Wno-conversion -Wno-sign-conversion -Wno-sign-compare)
    # Warnings the engine headers raise with Clang; none with GCC
    set(CF_HEADER_WARNINGS "")
    if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
        # Clang before 18 does not know this warning group
        list(APPEND CF_ENGINE_WARNINGS -Wno-format-truncation)
    else()
        # Raised by the engine headers in every C file that includes them, Shim/CfBridge.c among them (a
        # declaration without a prototype written in the bridge itself is then not reported by Clang; GCC
        # builds report it): with CF_AppData redirected,
        # the "extern CF_AppData_t CF_AppData;" of cf_app.h declares the accessor without a prototype,
        # and two configuration headers end without a newline
        set(CF_HEADER_WARNINGS -Wno-strict-prototypes -Wno-newline-eof)
        list(APPEND CF_ENGINE_WARNINGS ${CF_HEADER_WARNINGS})
    endif()
    set_source_files_properties(${CF_ENGINE_SOURCES} PROPERTIES COMPILE_OPTIONS "${CF_ENGINE_WARNINGS};${CF_VISIBILITY}")
    if(NOT CMAKE_C_COMPILER_ID STREQUAL "GNU")
        # cf_codec.c defines static inline 64-bit helpers that a build without large files does not call
        set_source_files_properties(
            "${CF_ENGINE_DIR}/cf_codec.c"
            PROPERTIES COMPILE_OPTIONS "${CF_ENGINE_WARNINGS};${CF_VISIBILITY};-Wno-unused-function"
        )
    endif()
    set_source_files_properties(
        "${CMAKE_CURRENT_LIST_DIR}/Shim/CfBridge.c"
        PROPERTIES COMPILE_OPTIONS "${CF_VISIBILITY};${CF_HEADER_WARNINGS}"
    )
    set_source_files_properties(
        "${CMAKE_CURRENT_LIST_DIR}/Shim/CfShim.cpp"
        PROPERTIES COMPILE_OPTIONS "${CF_VISIBILITY}"
    )
endif()

### Unit Tests ###
# The tests run the existing CfdpManager beside CfCfdpManager, as reference and as peer. Its tester
# base classes are autocoded by its own unit test module; they are compiled into this test too.
set(CFDPMANAGER_UT_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/../CfdpManager")
set(CFDPMANAGER_UT_GENERATED
    "${CFDPMANAGER_UT_BINARY_DIR}/CfdpManagerGTestBase.cpp"
    "${CFDPMANAGER_UT_BINARY_DIR}/CfdpManagerTesterBase.cpp"
    "${CFDPMANAGER_UT_BINARY_DIR}/CfdpManagerTesterHelpers.cpp"
)

register_fprime_ut(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/CfCfdpManager.fpp"
        "${CMAKE_CURRENT_LIST_DIR}/Types.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/CfCfdpManagerTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/CfCfdpManagerTester.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/CfdpManagerTester.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/EngineAccess.c"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/BehaviorTests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/RobustnessTests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/RequirementTests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/PayloadTests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/TickRateTests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/ChannelPeerTests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/EngineEventTests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/EngineEventCases.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/Link.cpp"
    DEPENDS
        STest
        Svc_Ccsds_CfdpManager
    UT_AUTO_HELPERS
)
# register_fprime_ut requires its SOURCES to exist when the build is generated, so these are added here
if (TARGET Svc_Ccsds_CfCfdpManager_ut_exe)
    # EngineAccess.c reads the engine headers, as the engine files do
    set_source_files_properties(
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/EngineAccess.c"
        PROPERTIES
            COMPILE_DEFINITIONS "${CF_ENGINE_DEFINITIONS}"
            INCLUDE_DIRECTORIES "${CF_ENGINE_INCLUDES}"
            # the inline functions of the engine headers
            COMPILE_OPTIONS "${CF_ENGINE_WARNINGS}"
    )
    set_source_files_properties(${CFDPMANAGER_UT_GENERATED} PROPERTIES GENERATED TRUE)
    target_sources(Svc_Ccsds_CfCfdpManager_ut_exe PRIVATE ${CFDPMANAGER_UT_GENERATED})
    add_dependencies(Svc_Ccsds_CfCfdpManager_ut_exe Svc_Ccsds_CfdpManager_ut_exe)
    # The vendored engine tree is the tree recorded in cf/SHA256SUMS, whose digest VendorCheck.cmake holds
    add_test(
        NAME cf-vendor-check
        COMMAND "${CMAKE_COMMAND}" "-DCF_DIR=${CMAKE_CURRENT_LIST_DIR}/cf" -P "${CMAKE_CURRENT_LIST_DIR}/VendorCheck.cmake"
    )
    # The typed engine events are the ones the engine sources of cf/ give
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(
        NAME cf-engine-events-check
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/tools/gen_engine_events.py" --check
    )
endif()
