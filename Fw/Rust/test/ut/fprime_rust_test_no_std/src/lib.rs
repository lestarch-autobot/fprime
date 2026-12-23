//! Code that panics, for the unit tests of Fw/Rust. Does not use the standard library
#![no_std]

/// Line of the panic in `fprime_rust_test_panic`
#[no_mangle]
pub static FPRIME_RUST_TEST_PANIC_LINE: u32 = line!() + 4;

#[no_mangle]
pub extern "C" fn fprime_rust_test_panic(value: u32) {
    panic!("no_std value {value}");
}
