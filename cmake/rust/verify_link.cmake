####
# verify_link.cmake:
#
# Script run after a binary with a Rust archive is linked. Fails, and deletes the binary, when the binary holds Rust code from
# elsewhere, e.g. from a Rust static library built outside of F Prime. Two such libraries link without an error unless they
# happen to define the same symbol.
#
# rustc names each object file it produces after a "codegen unit", and ELF binaries keep these names in their symbol table, so
# every unit in the binary must be one of the archive. Mach-O does not keep them. There, and as a second check, the copies of the
# core library are counted: each defines `core::panicking::panic_fmt` once.
#
# Expected -D arguments:
#   NM - path to nm
#   AR - path to ar
#   BINARY - path to the binary
#   ARCHIVE - path to its Rust archive
####
execute_process(COMMAND "${NM}" -a "${BINARY}" OUTPUT_VARIABLE SYMBOLS COMMAND_ERROR_IS_FATAL ANY)
# Not nm: it hands the members of an archive to linker plugins, which may not read what rustc wrote
execute_process(COMMAND "${AR}" t "${ARCHIVE}" OUTPUT_VARIABLE MEMBERS COMMAND_ERROR_IS_FATAL ANY)

# <crate>.<hash>-cgu.<number>, or only a hash in base 36 when cargo built incrementally
string(REPEAT "[0-9a-z]" 20 HASH)
string(REGEX MATCHALL " a ([^ \n]+-cgu\\.[0-9]+|${HASH}[0-9a-z]*)\n" UNITS "${SYMBOLS}")
set(FOREIGN)
foreach (UNIT IN LISTS UNITS)
    string(REGEX REPLACE "^ a (.*)\n$" "\\1" UNIT "${UNIT}")
    string(FIND "${MEMBERS}" ".${UNIT}." POSITION)
    if (POSITION EQUAL -1)
        list(APPEND FOREIGN "${UNIT}")
    endif()
endforeach()

# v0 and legacy symbol names; Mach-O adds an underscore
set(PANIC_FMT "_RNvNtCs[0-9A-Za-z]+_4core9panicking9panic_fmt|_ZN4core9panicking9panic_fmt17h[0-9a-f]+E")
string(REGEX MATCHALL "[Tt] _?(${PANIC_FMT})(\\.llvm\\.[0-9]+)?\n" COPIES "${SYMBOLS}")
list(LENGTH COPIES COPY_COUNT)
if (FOREIGN OR COPY_COUNT GREATER 1)
    file(REMOVE "${BINARY}")
    list(JOIN FOREIGN ", " FOREIGN)
    message(FATAL_ERROR "${BINARY} links Rust code that is not from its Rust archive (copies of the Rust core library: "
                        "${COPY_COUNT}; object files: ${FOREIGN}). Register the Rust code with register_fprime_rust_crate "
                        "instead of linking a Rust static library.")
endif()
