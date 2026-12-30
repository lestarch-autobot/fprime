register_fprime_library(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/Interfaces.fpp"
    DEPENDS
        Fw_Types
        Svc_FaultProtection_FaultConfig
)

### Unit Tests ###
# MonitorMachine is tested through MonitorMachineHarness, a test-only component that hosts an instance of it
if (BUILD_TESTING)
    add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/test/MonitorMachineHarness")
endif()

register_fprime_ut(
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/MonitorMachineTestMain.cpp"
    DEPENDS
        Svc_FaultProtection_Interfaces
        Svc_FaultProtection_Interfaces_test_MonitorMachineHarness
)
