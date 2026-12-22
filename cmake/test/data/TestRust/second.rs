//! A Rust static library built outside of F Prime, with a core library and a panic handler of its own
#![no_std]

#[panic_handler]
fn panic(_: &core::panic::PanicInfo<'_>) -> ! {
    loop {}
}

#[no_mangle]
pub extern "C" fn second_value(index: usize) -> u32 {
    [1, 2, 3][index]
}
