####
# FPrime CMakeLists.txt:
#
# SOURCES: list of source files (to be compiled)
# AUTOCODER_INPUTS: list of files to be passed to the autocoders
# DEPENDS: list of libraries that this module depends on
#
# More information in the F´ CMake API documentation:
# https://fprime.jpl.nasa.gov/devel/docs/reference/api/cmake/API/
#
####

register_fprime_library(
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/ApidSequenceValidator.cpp"
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/ApidSequenceValidator.fpp"
  DEPENDS
    Fw_DataStructures
    Svc_Ccsds_Utils
)

### Unit Tests ###
register_fprime_ut(
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/ApidSequenceValidatorTestMain.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/ApidSequenceValidatorTester.cpp"
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/ApidSequenceValidator.fpp"
  DEPENDS
    STest
    Svc_Ccsds_TestUtils
  UT_AUTO_HELPERS
)
