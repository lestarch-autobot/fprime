####
# F Prime CMakeLists.txt:
#
# SOURCES: list of source files (to be compiled)
# DEPENDS: list of libraries that this module depends on
####
register_fprime_library(
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/MonitorHelper.cpp"
    HEADERS
        "${CMAKE_CURRENT_LIST_DIR}/MonitorHelper.hpp"
    DEPENDS
        Fw_Types
        Svc_FaultProtection_Types
)

### Unit Tests ###
register_fprime_ut(
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/MonitorHelperTestMain.cpp"
    DEPENDS
        Svc_FaultProtection_MonitorHelper
)
