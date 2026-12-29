//! Test crate that does not use the Rust standard library
#![no_std]

const VALUES: [u32; 2] = [3, 7];

#[no_mangle]
pub extern "C" fn test_no_std_value(index: u32) -> u32 {
    // Out of bounds, this panics
    VALUES[index as usize]
}
