//! A Rust static library built outside of F Prime, with a panic handler of its own
#![no_std]

#[panic_handler]
fn panic(_: &core::panic::PanicInfo<'_>) -> ! {
    loop {}
}

#[cfg(can_panic)]
#[no_mangle]
pub extern "C" fn second_value(value: u32) -> u32 {
    [1, 2, 3][value as usize]
}

#[cfg(not(can_panic))]
#[no_mangle]
pub extern "C" fn second_value(value: u32) -> u32 {
    value.wrapping_mul(3)
}
