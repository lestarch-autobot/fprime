//! Raises every Rust panic of an executable as an F Prime assertion.
//!
//! F Prime's build system adds this crate to each Rust archive it builds. Without the standard library this crate is the
//! archive's panic handler. With it (feature `std`), the standard library owns the panic handler and this crate installs a
//! panic hook, and an allocator that reports when memory runs out. All report to `fprime_rust_panic` in `Fw/Rust/Panic.cpp`, which does not return.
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
        // Nothing here can panic: the standard library aborts on a panic inside of the panic hook
        let free = self.bytes.iter_mut().skip(self.len);
        let mut written = 0usize;
        for (slot, byte) in free.zip(text.bytes()) {
            *slot = byte;
            written = written.saturating_add(1);
        }
        self.len = self.len.saturating_add(written);
        if written == text.len() {
            Ok(())
        } else {
            Err(fmt::Error)
        }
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

/// Allocator of the standard library, except that running out of memory raises an assertion. The standard library would end
/// the process.
#[cfg(feature = "std")]
mod allocation {
    use core::panic::Location;
    use std::alloc::{GlobalAlloc, Layout, System};

    struct Allocator;

    fn check(pointer: *mut u8, size: usize) -> *mut u8 {
        if pointer.is_null() {
            super::report(
                Some(Location::caller()),
                format_args!("allocation of {size} bytes failed"),
            )
        }
        pointer
    }

    // SAFETY: every call goes to the system allocator unchanged, and its failures do not return
    unsafe impl GlobalAlloc for Allocator {
        unsafe fn alloc(&self, layout: Layout) -> *mut u8 {
            check(System.alloc(layout), layout.size())
        }
        unsafe fn alloc_zeroed(&self, layout: Layout) -> *mut u8 {
            check(System.alloc_zeroed(layout), layout.size())
        }
        unsafe fn realloc(&self, pointer: *mut u8, layout: Layout, size: usize) -> *mut u8 {
            check(System.realloc(pointer, layout, size), size)
        }
        unsafe fn dealloc(&self, pointer: *mut u8, layout: Layout) {
            System.dealloc(pointer, layout)
        }
    }

    #[global_allocator]
    static ALLOCATOR: Allocator = Allocator;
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
