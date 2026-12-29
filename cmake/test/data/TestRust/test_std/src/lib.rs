//! Test crate that uses the Rust standard library, an environment variable of the build, and a C function
mod value;

extern "C" {
    fn test_std_callback(value: u32) -> u32;
}

#[no_mangle]
pub extern "C" fn test_std_value() -> u32 {
    let text: String = value::VALUE.to_string();
    // SAFETY: the function has no preconditions
    unsafe { test_std_callback(text.parse().unwrap()) }
}
