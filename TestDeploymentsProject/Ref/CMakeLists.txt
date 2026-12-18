####
# 'Ref' Deployment:
#
# This sets up the build for the 'Ref' Application, including the custom reference
# components. In addition, it imports FPrime.cmake, which includes the core F Prime
# components.
####

# Ref instantiates Svc.WasmSequencer, which is disabled without a usable Rust toolchain
if (NOT TARGET Svc_WasmSequencer)
    fprime_cmake_fatal_error(
        "Ref requires Rust 1.87 or newer (cargo and rustc on PATH) for Svc_WasmSequencer.\n"
        "Install or update Rust: https://www.rust-lang.org/tools/install\n"
    )
endif()

# Add subdirectories for the Ref project specific components
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/SignalGen/")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/TypeDemo/")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/DpDemo/")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/ApidSequenceTester/")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/Top/")

register_fprime_deployment(
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/Main.cpp"
    DEPENDS
        ${PROJECT_NAME}_Top
)

# Opt-in, never default: gcov instrumentation of the hand-written sources of the APID sequence components and
# of their tester, for the development coverage run of the system test plans (test/int/apid_sequence_bench).
# An instrumented Ref is not the image a test campaign qualifies.
option(REF_APID_SEQUENCE_COVERAGE "Instrument the APID sequence components of Ref for gcov" OFF)
if (REF_APID_SEQUENCE_COVERAGE)
    set(REF_APID_SEQUENCE_COVERAGE_SOURCES
        "${FPRIME_FRAMEWORK_PATH}/Svc/Ccsds/ApidSequenceValidator/ApidSequenceValidator.cpp"
        "${FPRIME_FRAMEWORK_PATH}/Svc/Ccsds/ApidSequenceGenerator/ApidSequenceGenerator.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/ApidSequenceTester/ApidSequenceTester.cpp"
    )
    # The filter leaves out header code compiled into these three files, except their shared count arithmetic
    set_source_files_properties(${REF_APID_SEQUENCE_COVERAGE_SOURCES}
        TARGET_DIRECTORY Svc_Ccsds_ApidSequenceValidator Svc_Ccsds_ApidSequenceGenerator Ref_ApidSequenceTester
        PROPERTIES COMPILE_OPTIONS
            "--coverage;-fprofile-update=atomic;-fprofile-filter-files=(ApidSequence(Validator|Generator|Tester)\\.cpp|Utils/SequenceCount\\.hpp)$"
    )
    target_link_options("${PROJECT_NAME}" PRIVATE --coverage)
    # Named apart, so that installing it cannot replace the uninstrumented Ref
    set_target_properties("${PROJECT_NAME}" PROPERTIES OUTPUT_NAME "${PROJECT_NAME}-coverage")
endif()
# The following compile options will only apply to the deployment executable.
# The extra warnings trigger in core F Prime so we don't apply them there.
target_compile_options("${PROJECT_NAME}" PUBLIC -Wall)
target_compile_options("${PROJECT_NAME}" PUBLIC -Wextra)
target_compile_options("${PROJECT_NAME}" PUBLIC -Werror)
target_compile_options("${PROJECT_NAME}" PUBLIC -pedantic)
target_compile_options("${PROJECT_NAME}" PUBLIC -Wshadow)
target_compile_options("${PROJECT_NAME}" PUBLIC -Wconversion)
target_compile_options("${PROJECT_NAME}" PUBLIC -Wsign-conversion)
target_compile_options("${PROJECT_NAME}" PUBLIC -Wformat-security)
target_compile_options("${PROJECT_NAME}" PUBLIC -Wnon-virtual-dtor)
target_compile_options("${PROJECT_NAME}" PUBLIC -Wold-style-cast)
target_compile_options("${PROJECT_NAME}" PUBLIC -Woverloaded-virtual)
target_compile_options("${PROJECT_NAME}" PUBLIC -Wno-unused-parameter)
target_compile_options("${PROJECT_NAME}" PUBLIC -Wundef)
