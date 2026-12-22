//! Raises every Rust panic of an executable as an F Prime assertion.
//!
//! F Prime's build system adds this crate to each Rust archive it builds. Without the standard library this crate is the
//! archive's panic handler. With it (feature `std`), the standard library owns the panic handler and this crate installs a
//! panic hook. Both report to `fprime_rust_panic` in `Fw/Rust/Panic.cpp`, which does not return.
#![no_std]

#[cfg(feature = "std")]
extern crate std;

use core::fmt::{self, Write};
use core::panic::Location;

/// Longest panic message reported, in bytes
const MESSAGE_SIZE: usize = 256;

extern "C" {
    fn fprime_rust_panic(
        file: *const u8,
        file_len: usize,
        line: u32,
        message: *const u8,
        message_len: usize,
    ) -> !;
}

/// Fixed storage for a formatted panic message: what does not fit is dropped
struct Message {
    bytes: [u8; MESSAGE_SIZE],
    len: usize,
}

impl Write for Message {
    fn write_str(&mut self, text: &str) -> fmt::Result {
        for byte in text.bytes() {
            let slot = self.bytes.get_mut(self.len).ok_or(fmt::Error)?;
            *slot = byte;
            self.len += 1;
        }
        Ok(())
    }
}

fn report(location: Option<&Location<'_>>, text: impl fmt::Display) -> ! {
    let mut message = Message {
        bytes: [0; MESSAGE_SIZE],
        len: 0,
    };
    // An error means that the message is truncated
    let _ = write!(message, "{text}");
    let (file, line) = location.map_or(("", 0), |place| (place.file(), place.line()));
    // SAFETY: both ranges are valid for the call, which only reads them
    unsafe {
        fprime_rust_panic(
            file.as_ptr(),
            file.len(),
            line,
            message.bytes.as_ptr(),
            message.len,
        )
    }
}

/// Called by `Fw/Rust/Panic.cpp` during static initialization
#[no_mangle]
pub extern "C" fn fprime_rust_panic_init() {
    #[cfg(feature = "std")]
    std::panic::set_hook(std::boxed::Box::new(|info| {
        let payload = info.payload();
        let text = payload
            .downcast_ref::<&str>()
            .copied()
            .or_else(|| {
                payload
                    .downcast_ref::<std::string::String>()
                    .map(|text| text.as_str())
            })
            .unwrap_or("panic");
        report(info.location(), text)
    }));
}

#[cfg(not(feature = "std"))]
mod handler {
    #[panic_handler]
    fn panic(info: &core::panic::PanicInfo<'_>) -> ! {
        super::report(info.location(), info.message())
    }

    /// The precompiled `core` of hosted targets is built for unwinding and refers to this routine. Nothing calls it: F Prime
    /// builds archives with `panic = "abort"`.
    #[no_mangle]
    extern "C" fn rust_eh_personality() {}
}
