####
# FaultReference topology module
####
add_compile_options(
  -Wno-shadow
)

register_fprime_module(
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/instances.fpp"
    "${CMAKE_CURRENT_LIST_DIR}/system.fpp"
    "${CMAKE_CURRENT_LIST_DIR}/topology.fpp"
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/FaultReferenceTopology.cpp"
  DEPENDS
    Fw_Logger
    Svc_PosixTime
    Svc_FaultProtection_Subtopology
)
