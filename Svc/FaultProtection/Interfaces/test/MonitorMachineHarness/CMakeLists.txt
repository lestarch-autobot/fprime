# Test-only component hosting a MonitorMachine instance; built only for the unit test
register_fprime_module(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/MonitorMachineHarness.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/MonitorMachineHarness.cpp"
    DEPENDS
        Svc_FaultProtection_Interfaces
)

get_module_name(${CMAKE_CURRENT_LIST_DIR})
set_target_properties(${MODULE_NAME} PROPERTIES EXCLUDE_FROM_ALL TRUE)
