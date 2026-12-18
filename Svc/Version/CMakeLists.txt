####
# F prime CMakeLists.txt:
#
# SOURCE_FILES: combined list of source and autocoding files
# MOD_DEPS: (optional) module dependencies
# UT_SOURCE_FILES: list of source files for unit tests
#
####

# Uncomment and add any modules that this component depends on, else
# they might not be available when cmake tries to build this component.


register_fprime_module(
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/Version.fpp"
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/Version.cpp"
  HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/Version.hpp"
  DEPENDS
    Os
    version
)

register_fprime_ut(
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/Version.fpp"
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/version.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/VersionTester.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/VersionTestMain.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/Rules/Support.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/Rules/Versions.cpp"
  DEPENDS
    STest
  UT_AUTO_HELPERS
)

# The same tests against a VersionEnum with all 32 custom slots, which the default configuration
# (10 slots) cannot reach. VersionEnum is an FPP configuration type, so the model that uses it is
# autocoded again here, and the component is compiled into the test so that it sees that autocode.
register_fprime_ut(Svc_Version_slots32_ut_exe
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/Version.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/version.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/VersionTester.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/VersionTestMain.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/Rules/Support.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/Rules/Versions.cpp"
  DEPENDS
    STest
    Svc_Version
)
if (TARGET Svc_Version_slots32_ut_exe AND NOT FPRIME_IS_SUB_BUILD)
    set(SLOTS32_ROOT "${CMAKE_CURRENT_BINARY_DIR}/slots32")
    set(SLOTS32_CFG_FPP "${CMAKE_CURRENT_LIST_DIR}/test/ut/slots32/VersionCfg.fpp")
    set(SLOTS32_PORTS_FPP "${FPRIME_FRAMEWORK_PATH}/Svc/Ports/VersionPorts/VersionPorts.fpp")
    set(SLOTS32_COMPONENT_FPP "${CMAKE_CURRENT_LIST_DIR}/Version.fpp")
    set(SLOTS32_CFG_DIR "${SLOTS32_ROOT}/Svc/Version/test/ut/slots32")
    set(SLOTS32_PORTS_DIR "${SLOTS32_ROOT}/Svc/Ports/VersionPorts")
    set(SLOTS32_COMPONENT_DIR "${SLOTS32_ROOT}/Svc/Version")

    # Models imported by the three files above, without the default VersionEnum
    execute_process(
        COMMAND "${FPP_DEPEND}" "${CMAKE_BINARY_DIR}/locs.fpp"
            "${SLOTS32_CFG_FPP}" "${SLOTS32_PORTS_FPP}" "${SLOTS32_COMPONENT_FPP}"
        OUTPUT_VARIABLE SLOTS32_IMPORTS
        OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY
    )
    string(REPLACE "\n" ";" SLOTS32_IMPORTS "${SLOTS32_IMPORTS}")
    list(FILTER SLOTS32_IMPORTS EXCLUDE REGEX "/config/VersionCfg\\.fpp$")
    list(JOIN SLOTS32_IMPORTS "," SLOTS32_IMPORTS_COMMA_SEP)
    get_property(SLOTS32_LOCATIONS TARGET "${FPRIME_GLOBAL_INTERFACE_TARGET}" PROPERTY FPRIME_LOCATIONS)
    list(JOIN SLOTS32_LOCATIONS "," SLOTS32_LOCATIONS_COMMA_SEP)

    set(SLOTS32_CFG_GENERATED "${SLOTS32_CFG_DIR}/VersionEnumEnumAc.cpp")
    set(SLOTS32_PORTS_GENERATED
        "${SLOTS32_PORTS_DIR}/VersionPortAc.cpp"
        "${SLOTS32_PORTS_DIR}/VersionStatusEnumAc.cpp"
    )
    set(SLOTS32_COMPONENT_GENERATED
        "${SLOTS32_COMPONENT_DIR}/VersionComponentAc.cpp"
        "${SLOTS32_COMPONENT_DIR}/CustomVersionDbSerializableAc.cpp"
        "${SLOTS32_COMPONENT_DIR}/VersionEnabledEnumAc.cpp"
        "${SLOTS32_COMPONENT_DIR}/VersionTypeEnumAc.cpp"
    )
    set(SLOTS32_TEST_GENERATED
        "${SLOTS32_COMPONENT_DIR}/VersionGTestBase.cpp"
        "${SLOTS32_COMPONENT_DIR}/VersionTesterBase.cpp"
        "${SLOTS32_COMPONENT_DIR}/VersionTesterHelpers.cpp"
    )
    add_custom_command(
        OUTPUT ${SLOTS32_CFG_GENERATED}
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${SLOTS32_CFG_DIR}"
        COMMAND "${FPP_TO_CPP}" -d "${SLOTS32_CFG_DIR}" -i "${SLOTS32_IMPORTS_COMMA_SEP}"
            -p "${SLOTS32_LOCATIONS_COMMA_SEP}" "${SLOTS32_CFG_FPP}"
        DEPENDS "${SLOTS32_CFG_FPP}" ${SLOTS32_IMPORTS}
    )
    add_custom_command(
        OUTPUT ${SLOTS32_PORTS_GENERATED}
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${SLOTS32_PORTS_DIR}"
        COMMAND "${FPP_TO_CPP}" -d "${SLOTS32_PORTS_DIR}" -i "${SLOTS32_IMPORTS_COMMA_SEP},${SLOTS32_CFG_FPP}"
            -p "${SLOTS32_LOCATIONS_COMMA_SEP}" "${SLOTS32_PORTS_FPP}"
        DEPENDS "${SLOTS32_CFG_FPP}" "${SLOTS32_PORTS_FPP}" ${SLOTS32_IMPORTS}
    )
    add_custom_command(
        OUTPUT ${SLOTS32_COMPONENT_GENERATED}
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${SLOTS32_COMPONENT_DIR}"
        COMMAND "${FPP_TO_CPP}" -d "${SLOTS32_COMPONENT_DIR}"
            -i "${SLOTS32_IMPORTS_COMMA_SEP},${SLOTS32_CFG_FPP},${SLOTS32_PORTS_FPP}"
            -p "${SLOTS32_LOCATIONS_COMMA_SEP}" "${SLOTS32_COMPONENT_FPP}"
        DEPENDS "${SLOTS32_CFG_FPP}" "${SLOTS32_PORTS_FPP}" "${SLOTS32_COMPONENT_FPP}" ${SLOTS32_IMPORTS}
    )
    add_custom_command(
        OUTPUT ${SLOTS32_TEST_GENERATED}
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${SLOTS32_COMPONENT_DIR}"
        COMMAND "${FPP_TO_CPP}" -u -a -d "${SLOTS32_COMPONENT_DIR}"
            -i "${SLOTS32_IMPORTS_COMMA_SEP},${SLOTS32_CFG_FPP},${SLOTS32_PORTS_FPP}"
            -p "${SLOTS32_LOCATIONS_COMMA_SEP}" "${SLOTS32_COMPONENT_FPP}"
        DEPENDS "${SLOTS32_CFG_FPP}" "${SLOTS32_PORTS_FPP}" "${SLOTS32_COMPONENT_FPP}" ${SLOTS32_IMPORTS}
    )
    target_sources(Svc_Version_slots32_ut_exe PRIVATE
        ${SLOTS32_CFG_GENERATED}
        ${SLOTS32_PORTS_GENERATED}
        ${SLOTS32_COMPONENT_GENERATED}
        ${SLOTS32_TEST_GENERATED}
    )
    target_include_directories(Svc_Version_slots32_ut_exe BEFORE PRIVATE
        "${SLOTS32_ROOT}" "${SLOTS32_COMPONENT_DIR}" "${CMAKE_CURRENT_LIST_DIR}/test/ut")
    # This executable compiles the component, the port and their autocode itself. It must not also
    # link those libraries, which are built with the default configuration.
    get_target_property(SLOTS32_UT_LIBRARIES Svc_Version_slots32_ut_exe LINK_LIBRARIES)
    get_target_property(SLOTS32_COMPONENT_LIBRARIES Svc_Version LINK_LIBRARIES)
    list(APPEND SLOTS32_UT_LIBRARIES ${SLOTS32_COMPONENT_LIBRARIES})
    list(REMOVE_ITEM SLOTS32_UT_LIBRARIES Svc_Version Svc_Ports_VersionPorts)
    list(REMOVE_DUPLICATES SLOTS32_UT_LIBRARIES)
    set_property(TARGET Svc_Version_slots32_ut_exe PROPERTY LINK_LIBRARIES "${SLOTS32_UT_LIBRARIES}")
endif()
