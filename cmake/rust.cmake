####
# rust.cmake:
#
# Builds the Rust code of each linked binary into one static library, its Rust archive. A Rust static library contains a copy
# of the Rust standard library, or of its core, and a panic handler, so a binary must not link two of them. Modules therefore
# register crates (`register_fprime_rust_crate`) and never build a static library. Once the project is configured, this file
# finds the crates each binary depends on and adds the archive that holds them.
#
# The archive takes its place in the link through the crate targets. A crate target links "the archive of the binary being
# linked", a generator expression that reads FPRIME_RUST_ARCHIVE from that binary, so the archive follows the modules that
# use the crate without a change to any module.
####
include_guard()
include(utilities)
# Absolute paths in the dependency file of an archive, also for projects that ask for an older version of CMake
cmake_policy(SET CMP0116 NEW)

set(FPRIME__INTERNAL_RUST_PANIC_CRATE "${CMAKE_CURRENT_LIST_DIR}/../Fw/Rust/fprime_panic")
cmake_path(NORMAL_PATH FPRIME__INTERNAL_RUST_PANIC_CRATE)
set(FPRIME__INTERNAL_RUST_PANIC_CRATE "${FPRIME__INTERNAL_RUST_PANIC_CRATE}" CACHE INTERNAL "Crate reporting Rust panics" FORCE)

####
# Function `fprime__internal_rust_toolchain`:
#
# Inspects cargo once per configuration. Sets global properties:
# - FPRIME_RUST_VERSION, FPRIME_RUST_HOST: version and host triple of cargo; unset when cargo is not usable
# - FPRIME_RUST_TARGET: triple to build for: RUST_TARGET_TRIPLE, set by the toolchain file, or else the host triple
# - FPRIME_RUST_ERROR: why cargo is not usable
####
function(fprime__internal_rust_toolchain)
    get_property(INSPECTED GLOBAL PROPERTY FPRIME_RUST_ERROR SET)
    if (INSPECTED)
        return()
    endif()
    set(ERROR "")
    if (NOT CARGO)
        set(ERROR "cargo not found")
    else()
        execute_process(COMMAND "${CARGO}" -vV OUTPUT_VARIABLE OUTPUT ERROR_VARIABLE OUTPUT_ERROR RESULT_VARIABLE RESULT)
        if (NOT RESULT EQUAL 0)
            set(ERROR "'${CARGO} -vV' failed (${RESULT}) ${OUTPUT_ERROR}")
        elseif (NOT OUTPUT MATCHES "cargo ([0-9]+(\\.[0-9]+)*)")
            set(ERROR "could not parse a version out of '${OUTPUT}'")
        else()
            set_property(GLOBAL PROPERTY FPRIME_RUST_VERSION "${CMAKE_MATCH_1}")
        endif()
        if (OUTPUT MATCHES "host: ([^ \n]+)")
            set_property(GLOBAL PROPERTY FPRIME_RUST_HOST "${CMAKE_MATCH_1}")
            set_property(GLOBAL PROPERTY FPRIME_RUST_TARGET "${CMAKE_MATCH_1}")
        elseif (NOT ERROR)
            set(ERROR "could not determine the Rust host triple from '${CARGO} -vV'")
        endif()
    endif()
    if (RUST_TARGET_TRIPLE)
        set_property(GLOBAL PROPERTY FPRIME_RUST_TARGET "${RUST_TARGET_TRIPLE}")
    endif()
    set_property(GLOBAL PROPERTY FPRIME_RUST_ERROR "${ERROR}")
endfunction(fprime__internal_rust_toolchain)

####
# Function `fprime__internal_check_rust`:
#
# Implements `fprime_check_rust`.
####
function(fprime__internal_check_rust REASON_VAR CRATE_DIRECTORY)
    fprime__internal_rust_toolchain()
    get_property(REASON GLOBAL PROPERTY FPRIME_RUST_ERROR)
    get_property(VERSION GLOBAL PROPERTY FPRIME_RUST_VERSION)
    foreach (CRATE IN ITEMS "${CRATE_DIRECTORY}" "${FPRIME__INTERNAL_RUST_PANIC_CRATE}")
        file(STRINGS "${CRATE}/Cargo.toml" MINIMUM REGEX "^rust-version *= *\"")
        if (NOT REASON AND MINIMUM MATCHES "\"([0-9.]+)\"" AND VERSION VERSION_LESS CMAKE_MATCH_1)
            set(REASON "cargo ${VERSION} at ${CARGO} is older than the ${CMAKE_MATCH_1} that ${CRATE} requires")
        endif()
    endforeach()
    set("${REASON_VAR}" "${REASON}" PARENT_SCOPE)
endfunction(fprime__internal_check_rust)

####
# Function `fprime__internal_register_rust_crate`:
#
# Implements `register_fprime_rust_crate`.
####
function(fprime__internal_register_rust_crate CRATE_TARGET CRATE NO_STD DEPENDS ENVIRONMENT)
    add_library("${CRATE_TARGET}" INTERFACE)
    if (FPRIME_IS_SUB_BUILD)
        return()
    endif()
    set_target_properties("${CRATE_TARGET}" PROPERTIES
        FPRIME_RUST_CRATE "${CRATE}"
        FPRIME_RUST_NO_STD "${NO_STD}"
        FPRIME_RUST_DEPENDS "${DEPENDS}"
        FPRIME_RUST_ENVIRONMENT "${ENVIRONMENT}"
        INTERFACE_LINK_LIBRARIES "$<TARGET_PROPERTY:FPRIME_RUST_ARCHIVE>"
    )
    set_property(GLOBAL PROPERTY FPRIME_HAS_RUST_CRATES TRUE)
endfunction(fprime__internal_register_rust_crate)

####
# Function `fprime__internal_find_linked_binaries`:
#
# Lists the targets of a directory, and of the directories below it, that a linker produces.
#
# - **DIRECTORY:** directory to search
# - **EXECUTABLES_VAR:** set to the executables, and the modules loaded at run time
# - **SHARED_VAR:** set to the shared libraries
####
function(fprime__internal_find_linked_binaries DIRECTORY EXECUTABLES_VAR SHARED_VAR)
    set(EXECUTABLES)
    set(SHARED)
    get_property(TARGETS DIRECTORY "${DIRECTORY}" PROPERTY BUILDSYSTEM_TARGETS)
    foreach (CANDIDATE IN LISTS TARGETS)
        get_target_property(CANDIDATE_TYPE "${CANDIDATE}" TYPE)
        if (CANDIDATE_TYPE STREQUAL "EXECUTABLE" OR CANDIDATE_TYPE STREQUAL "MODULE_LIBRARY")
            list(APPEND EXECUTABLES "${CANDIDATE}")
        elseif (CANDIDATE_TYPE STREQUAL "SHARED_LIBRARY")
            list(APPEND SHARED "${CANDIDATE}")
        endif()
    endforeach()
    get_property(CHILDREN DIRECTORY "${DIRECTORY}" PROPERTY SUBDIRECTORIES)
    foreach (CHILD IN LISTS CHILDREN)
        fprime__internal_find_linked_binaries("${CHILD}" CHILD_EXECUTABLES CHILD_SHARED)
        list(APPEND EXECUTABLES ${CHILD_EXECUTABLES})
        list(APPEND SHARED ${CHILD_SHARED})
    endforeach()
    set("${EXECUTABLES_VAR}" "${EXECUTABLES}" PARENT_SCOPE)
    set("${SHARED_VAR}" "${SHARED}" PARENT_SCOPE)
endfunction(fprime__internal_find_linked_binaries)

####
# Function `fprime__internal_link_closure`:
#
# Lists everything a target links, directly and through its dependencies, including what the C++ dependencies of Rust crates
# link. CMake evaluates generator expressions after the configuration, so every target that one names is followed, whether or
# not the expression selects it.
#
# - **ROOT:** target to start from
# - **TARGETS_VAR:** set to the targets, starting with ROOT
# - **CRATES_VAR:** set to those that are Rust crates
####
function(fprime__internal_link_closure ROOT TARGETS_VAR CRATES_VAR)
    set(FOUND "${ROOT}")
    set(CRATES)
    set(PENDING "${ROOT}")
    while (PENDING)
        list(POP_FRONT PENDING CURRENT)
        set(LINKS)
        foreach (PROPERTY IN ITEMS LINK_LIBRARIES INTERFACE_LINK_LIBRARIES FPRIME_RUST_DEPENDS)
            get_target_property(PROPERTY_LINKS "${CURRENT}" "${PROPERTY}")
            if (PROPERTY_LINKS)
                list(APPEND LINKS ${PROPERTY_LINKS})
            endif()
        endforeach()
        get_target_property(CRATE "${CURRENT}" FPRIME_RUST_CRATE)
        if (CRATE)
            list(APPEND CRATES "${CURRENT}")
        endif()
        string(REGEX MATCHALL "([A-Za-z0-9_.+/-]|::)+" LINKS "${LINKS}")
        foreach (LINK IN LISTS LINKS)
            if (TARGET "${LINK}" AND NOT "${LINK}" IN_LIST FOUND)
                list(APPEND FOUND "${LINK}")
                list(APPEND PENDING "${LINK}")
            endif()
        endforeach()
    endwhile()
    set("${TARGETS_VAR}" "${FOUND}" PARENT_SCOPE)
    set("${CRATES_VAR}" "${CRATES}" PARENT_SCOPE)
endfunction(fprime__internal_link_closure)

####
# Function `fprime__internal_rust_system_libraries`:
#
# Asks rustc which system libraries the Rust standard library needs on the target.
#
# - **LIBRARIES_VAR:** set to the libraries, as linker flags
####
function(fprime__internal_rust_system_libraries LIBRARIES_VAR)
    get_property(KNOWN GLOBAL PROPERTY FPRIME_RUST_SYSTEM_LIBRARIES SET)
    if (NOT KNOWN)
        get_property(RUST_TARGET GLOBAL PROPERTY FPRIME_RUST_TARGET)
        set(PROBE_DIRECTORY "${CMAKE_BINARY_DIR}/rust")
        file(WRITE "${PROBE_DIRECTORY}/probe.rs" "")
        execute_process(
            COMMAND rustc --print native-static-libs --crate-type staticlib --target "${RUST_TARGET}"
                -o "${PROBE_DIRECTORY}/probe.a" "${PROBE_DIRECTORY}/probe.rs"
            WORKING_DIRECTORY "${PROBE_DIRECTORY}"
            ERROR_VARIABLE OUTPUT
            RESULT_VARIABLE RESULT
        )
        if (NOT RESULT EQUAL 0)
            fprime_cmake_fatal_error("[rust] rustc cannot build for ${RUST_TARGET} with the Rust standard library:\n${OUTPUT}")
        endif()
        set(LIBRARIES)
        if (OUTPUT MATCHES "native-static-libs: ([^\n]*)")
            separate_arguments(LIBRARIES UNIX_COMMAND "${CMAKE_MATCH_1}")
        endif()
        set_property(GLOBAL PROPERTY FPRIME_RUST_SYSTEM_LIBRARIES "${LIBRARIES}")
    endif()
    get_property(LIBRARIES GLOBAL PROPERTY FPRIME_RUST_SYSTEM_LIBRARIES)
    set("${LIBRARIES_VAR}" "${LIBRARIES}" PARENT_SCOPE)
endfunction(fprime__internal_rust_system_libraries)

####
# Function `fprime__internal_add_rust_archive`:
#
# Adds the Rust archive of a binary, built from the supplied crates.
#
# - **BINARY:** target that links the archive
# - **CRATES:** crate targets the binary depends on
# - **WHOLE:** whether to link all of the archive, or only what is used
####
function(fprime__internal_add_rust_archive BINARY CRATES WHOLE)
    set(CRATE_ARGUMENTS)
    set(ENVIRONMENT)
    set(DEPENDS)
    set(STD_ARGUMENT)
    set(SYSTEM_LIBRARIES)
    foreach (CRATE_TARGET IN LISTS CRATES)
        foreach (PROPERTY IN ITEMS CRATE NO_STD DEPENDS ENVIRONMENT)
            get_target_property("CRATE_${PROPERTY}" "${CRATE_TARGET}" "FPRIME_RUST_${PROPERTY}")
        endforeach()
        fprime__internal_check_rust(REASON "${CRATE_CRATE}")
        if (REASON)
            fprime_cmake_fatal_error("[rust] ${BINARY} depends on the Rust crate ${CRATE_TARGET}: ${REASON}")
        endif()
        list(APPEND CRATE_ARGUMENTS "${CRATE_CRATE}")
        if (NOT CRATE_NO_STD)
            set(STD_ARGUMENT "--std")
            fprime__internal_rust_system_libraries(SYSTEM_LIBRARIES)
        endif()
        if (CRATE_DEPENDS)
            list(APPEND DEPENDS ${CRATE_DEPENDS})
        endif()
        foreach (SETTING IN LISTS CRATE_ENVIRONMENT)
            string(REGEX REPLACE "=.*" "" NAME "${SETTING}")
            set(CONFLICTS "${ENVIRONMENT}")
            list(FILTER CONFLICTS INCLUDE REGEX "^${NAME}=")
            list(REMOVE_ITEM CONFLICTS "${SETTING}")
            if (CONFLICTS)
                fprime_cmake_fatal_error("[rust] Two crates of ${BINARY} need different values: ${CONFLICTS}, ${SETTING}")
            endif()
            list(APPEND ENVIRONMENT "${SETTING}")
        endforeach()
    endforeach()
    list(REMOVE_DUPLICATES CRATE_ARGUMENTS)
    list(REMOVE_DUPLICATES ENVIRONMENT)
    list(APPEND DEPENDS Fw_Rust)
    list(REMOVE_DUPLICATES DEPENDS)
    list(REMOVE_ITEM DEPENDS "${BINARY}")
    list(TRANSFORM CRATE_ARGUMENTS PREPEND "--crate=")
    list(TRANSFORM ENVIRONMENT PREPEND "--environment=")
    get_target_property(ROOTS "${FPRIME_GLOBAL_INTERFACE_TARGET}" FPRIME_LOCATIONS)
    list(TRANSFORM ROOTS PREPEND "--root=")

    # Cargo names the output directory of its dev profile "debug"
    set(PROFILE release)
    set(PROFILE_DIRECTORY release)
    if (CMAKE_BUILD_TYPE STREQUAL "Debug")
        set(PROFILE dev)
        set(PROFILE_DIRECTORY debug)
    endif()
    get_property(RUST_TARGET GLOBAL PROPERTY FPRIME_RUST_TARGET)
    get_property(RUST_HOST GLOBAL PROPERTY FPRIME_RUST_HOST)
    string(REGEX REPLACE "[^A-Za-z0-9_]" "_" PACKAGE "fprime_rust_${BINARY}")
    set(DIRECTORY "${CMAKE_BINARY_DIR}/rust/${BINARY}")
    set(ARCHIVE "${DIRECTORY}/target/${RUST_TARGET}/${PROFILE_DIRECTORY}/lib${PACKAGE}.a")
    set(SCRIPT "${FPRIME_FRAMEWORK_PATH}/cmake/rust/rust_archive.py")
    file(MAKE_DIRECTORY "${DIRECTORY}")
    add_custom_command(
        OUTPUT "${ARCHIVE}"
        COMMAND "${PYTHON}" "${SCRIPT}"
            "--cargo=${CARGO}" "--name=${PACKAGE}" "--directory=${DIRECTORY}" "--archive=${ARCHIVE}"
            "--depfile=${DIRECTORY}/archive.d" "--profile=${PROFILE}" "--target=${RUST_TARGET}" "--host=${RUST_HOST}"
            "--panic-crate=${FPRIME__INTERNAL_RUST_PANIC_CRATE}" ${STD_ARGUMENT} ${CRATE_ARGUMENTS} ${ENVIRONMENT} ${ROOTS}
        DEPENDS "${SCRIPT}" "${FPRIME_FRAMEWORK_PATH}/cmake/rust/rustc_wrapper.py"
        DEPFILE "${DIRECTORY}/archive.d"
        WORKING_DIRECTORY "${DIRECTORY}"
        COMMENT "Building the Rust archive of ${BINARY}"
        VERBATIM
    )
    add_custom_target("${BINARY}_rust_archive_build" DEPENDS "${ARCHIVE}")
    # The modules a crate depends on may generate its sources
    add_dependencies("${BINARY}_rust_archive_build" ${DEPENDS})

    add_library("${BINARY}_rust_archive" STATIC IMPORTED GLOBAL)
    add_dependencies("${BINARY}_rust_archive" "${BINARY}_rust_archive_build")
    # Nothing else refers to the panic support, and a linker only takes what is referred to
    set(PANIC_SYMBOL fprime_rust_panic_init)
    if (APPLE)
        set(PANIC_SYMBOL "_${PANIC_SYMBOL}")
    endif()
    set_target_properties("${BINARY}_rust_archive" PROPERTIES
        IMPORTED_LOCATION "${ARCHIVE}"
        INTERFACE_LINK_LIBRARIES "${DEPENDS};${SYSTEM_LIBRARIES}"
        # The linker lists the files it uses, for link.py. GNU ld lists members of archives if the option is there twice
        INTERFACE_LINK_OPTIONS "LINKER:-u,${PANIC_SYMBOL};LINKER:-t,-t"
    )
    if (WHOLE AND NOT APPLE)
        set_property(TARGET "${BINARY}_rust_archive" APPEND PROPERTY
            INTERFACE_LINK_OPTIONS "LINKER:--whole-archive,${ARCHIVE},--no-whole-archive")
    endif()
    # The check is part of the link. A program that the project already puts in front of links still runs
    get_target_property(SOURCE_DIRECTORY "${BINARY}" SOURCE_DIR)
    get_property(LAUNCHER TARGET "${BINARY}" PROPERTY RULE_LAUNCH_LINK)
    if (NOT LAUNCHER)
        get_property(LAUNCHER DIRECTORY "${SOURCE_DIRECTORY}" PROPERTY RULE_LAUNCH_LINK)
    endif()
    if (NOT LAUNCHER)
        get_property(LAUNCHER GLOBAL PROPERTY RULE_LAUNCH_LINK)
    endif()
    set_target_properties("${BINARY}" PROPERTIES
        FPRIME_RUST_ARCHIVE "${BINARY}_rust_archive"
        RULE_LAUNCH_LINK "\"${PYTHON}\" \"${FPRIME_FRAMEWORK_PATH}/cmake/rust/link.py\" \"${ARCHIVE}\" <TARGET> ${LAUNCHER}"
    )
    list(JOIN CRATES ", " CRATE_NAMES)
    fprime_cmake_status("[rust] ${BINARY} links the Rust crates: ${CRATE_NAMES}")
endfunction(fprime__internal_add_rust_archive)

####
# Function `fprime__internal_setup_rust_archives`:
#
# Adds a Rust archive to each binary that depends on a Rust crate: executables, modules loaded at run time, and shared
# libraries that no other binary links. A shared library linked by an executable takes the Rust code from the executable, so
# that the process holds it once. Runs deferred to the end of the top-level directory, when every dependency is known.
####
function(fprime__internal_setup_rust_archives)
    get_property(HAS_CRATES GLOBAL PROPERTY FPRIME_HAS_RUST_CRATES)
    if (NOT HAS_CRATES)
        return()
    endif()
    if (NOT CMAKE_GENERATOR MATCHES "Makefiles|Ninja")
        message(WARNING "[rust] ${CMAKE_GENERATOR} does not run the check that executables link Rust code only from their Rust archive")
    endif()
    fprime__internal_find_linked_binaries("${CMAKE_SOURCE_DIR}" EXECUTABLES SHARED)
    set(LINKED)
    foreach (BINARY IN LISTS EXECUTABLES SHARED)
        fprime__internal_link_closure("${BINARY}" "CLOSURE_${BINARY}" "CRATES_${BINARY}")
        list(REMOVE_ITEM "CLOSURE_${BINARY}" "${BINARY}")
        list(APPEND LINKED ${CLOSURE_${BINARY}})
    endforeach()
    list(REMOVE_ITEM SHARED "" ${LINKED})
    foreach (BINARY IN LISTS EXECUTABLES SHARED)
        if (CRATES_${BINARY})
            # GNU ld may read a shared library that only other shared libraries need after the archive, too late to take crates
            # for it
            set(WHOLE FALSE)
            foreach (LIBRARY IN LISTS CLOSURE_${BINARY})
                if (CRATES_${LIBRARY})
                    set(WHOLE TRUE)
                endif()
            endforeach()
            fprime__internal_add_rust_archive("${BINARY}" "${CRATES_${BINARY}}" "${WHOLE}")
        endif()
    endforeach()
endfunction(fprime__internal_setup_rust_archives)
