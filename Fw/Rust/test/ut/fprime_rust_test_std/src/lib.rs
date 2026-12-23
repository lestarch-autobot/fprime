//! Code that panics, for the unit tests of Fw/Rust. Uses the standard library

/// Line of the panic in `fprime_rust_test_panic`
#[no_mangle]
pub static FPRIME_RUST_TEST_PANIC_LINE: u32 = line!() + 5;

#[no_mangle]
pub extern "C" fn fprime_rust_test_panic(value: u32) {
    let text = String::from("std value");
    panic!("{text} {value}");
}

/// Allocates and frees memory
#[no_mangle]
pub extern "C" fn fprime_rust_test_allocate(size: usize) {
    std::hint::black_box(Vec::<u8>::with_capacity(size));
}
