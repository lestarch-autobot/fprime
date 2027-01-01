####
# F Prime CMakeLists.txt:
#
# SOURCES: list of source files (to be compiled)
# AUTOCODER_INPUTS: list of files to be passed to the autocoders
# DEPENDS: list of libraries that this module depends on
####
register_fprime_library(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/ComponentStoreTester.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/ComponentStoreTester.cpp"
)

register_fprime_ut(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/ComponentStoreTester.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/ComponentStoreTesterTester.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/ComponentStoreTesterTestMain.cpp"
    UT_AUTO_HELPERS
)
