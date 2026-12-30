####
# 'FaultProtectionProject' Project:
#
# This is the project that contains the fault protection reference deployment:
# - The 'FaultReference' deployment, a minimal deployment demonstrating Svc/FaultProtection: a monitored component reports
#   a fault and the FaultManager recovers it by dispatching command sequences.
#
# It is its own project because it overrides framework configuration (FaultConfig and CdhCore configuration).
####

# Allow CMake 3.0 - 4.0 projects to set the VERSION variable in the `project` call
cmake_policy(SET CMP0048 NEW)
# CMake basic setup: version consistent with requirements.txt, and define a project
cmake_minimum_required(VERSION 3.28)
project(FaultReference VERSION 1.0.0 LANGUAGES C CXX)

# Find the fprime package and include the core codebase
set(FPRIME_INCLUDE_FRAMEWORK_CODE OFF)
find_package(FPrime REQUIRED PATHS "${CMAKE_CURRENT_LIST_DIR}/..")
register_fprime_project()

# Hold this project to the same warning set F Prime validates against. The flags F Prime requires in
# order to build arrive with the framework targets themselves.
fprime_add_validation_flags()
add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/.." "F-Prime")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/Config/")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/FaultReference/")
