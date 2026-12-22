####
# verify_link.cmake:
#
# Script run after a binary with a Rust archive is linked. Fails, and deletes the binary, when the binary holds more than one
# copy of the Rust core library: Rust code then reached it by another way than its archive, e.g. from a Rust static library
# built outside of F Prime. Two such libraries link without an error unless they happen to define the same symbol.
#
# Every copy of the core library defines `core::panicking::panic_fmt` once.
#
# Expected -D arguments:
#   NM - path to nm
#   BINARY - path to the binary
####
execute_process(COMMAND "${NM}" "${BINARY}" OUTPUT_VARIABLE SYMBOLS COMMAND_ERROR_IS_FATAL ANY)
# v0 and legacy symbol names; Mach-O adds an underscore
set(PANIC_FMT "_RNvNtCs[0-9A-Za-z]+_4core9panicking9panic_fmt|_ZN4core9panicking9panic_fmt17h[0-9a-f]+E")
string(REGEX MATCHALL "[Tt] _?(${PANIC_FMT})(\\.llvm\\.[0-9]+)?\n" COPIES "${SYMBOLS}")
list(LENGTH COPIES COPY_COUNT)
if (COPY_COUNT GREATER 1)
    file(REMOVE "${BINARY}")
    message(FATAL_ERROR "${BINARY} was linked with ${COPY_COUNT} copies of the Rust core library. Register the Rust code "
                        "it links with register_fprime_rust_crate instead of linking a Rust static library.")
endif()
