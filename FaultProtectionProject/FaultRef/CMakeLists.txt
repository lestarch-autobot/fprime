####
# 'FaultRef' Deployment:
#
# This sets up the build for the 'FaultRef' application: the fault protection reference deployment. It adds the
# configuration overrides, the monitored demonstration component, and the topology.
####

# Add subdirectories for the FaultRef project specific components
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/Config/")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/MonitoredCounter/")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/Top/")

register_fprime_deployment(
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/Main.cpp"
    DEPENDS
        ${PROJECT_NAME}_Top
)

# Fault response sequences: compiled against the deployment dictionary and installed beside the binary, in the
# directory the topology hands to the SequenceResponder (bin/fault-seq/<step name>.seq)
skip_on_sub_build()
find_program(FPRIME_SEQGEN fprime-seqgen)
if (FPRIME_SEQGEN)
    set(FAULT_SEQUENCE_DICTIONARY "${CMAKE_CURRENT_BINARY_DIR}/Top/${PROJECT_NAME}TopologyDictionary.json")
    set(FAULT_SEQUENCE_DIRECTORY "${FPRIME_INSTALL_DEST}/${TOOLCHAIN_NAME}/${PROJECT_NAME}/bin/fault-seq")
    set(FAULT_SEQUENCE_BINARIES)
    foreach (FAULT_SEQUENCE IN ITEMS RESET_COUNT_SEQUENCE ACKNOWLEDGE_SEQUENCE)
        set(FAULT_SEQUENCE_SOURCE "${CMAKE_CURRENT_LIST_DIR}/sequences/${FAULT_SEQUENCE}.seq")
        set(FAULT_SEQUENCE_BINARY "${FAULT_SEQUENCE_DIRECTORY}/${FAULT_SEQUENCE}.seq")
        add_custom_command(OUTPUT "${FAULT_SEQUENCE_BINARY}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${FAULT_SEQUENCE_DIRECTORY}"
            COMMAND "${FPRIME_SEQGEN}" --dictionary "${FAULT_SEQUENCE_DICTIONARY}"
                "${FAULT_SEQUENCE_SOURCE}" "${FAULT_SEQUENCE_BINARY}"
            DEPENDS "${FAULT_SEQUENCE_SOURCE}" "${FAULT_SEQUENCE_DICTIONARY}"
            COMMENT "Compiling fault response sequence ${FAULT_SEQUENCE}"
        )
        list(APPEND FAULT_SEQUENCE_BINARIES "${FAULT_SEQUENCE_BINARY}")
    endforeach ()
    add_custom_target("${PROJECT_NAME}_fault_sequences" ALL DEPENDS ${FAULT_SEQUENCE_BINARIES})
    add_dependencies("${PROJECT_NAME}_fault_sequences" "${PROJECT_NAME}_dictionary")
    add_dependencies("${PROJECT_NAME}" "${PROJECT_NAME}_fault_sequences")
else ()
    message(WARNING "fprime-seqgen not found: fault response sequences are not built (pip install fprime-gds)")
endif ()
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
