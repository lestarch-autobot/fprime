// ======================================================================
// \title  Panic.cpp
// \author lestarch-autobot
// \brief  cpp file for the handling of Rust panics
//
// \copyright
// Copyright 2026, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
// ======================================================================
#include <Fw/Rust/Panic.hpp>

#include <Fw/Logger/Logger.hpp>
#include <Fw/Time/TimeInterval.hpp>
#include <Fw/Types/Assert.hpp>
#include <Fw/Types/String.hpp>
#include <Os/Task.hpp>

//! Rust side of this module: makes panics reach fprime_rust_panic when the Rust standard library owns the panic handler
extern "C" void fprime_rust_panic_init();

namespace {

//! Prepares the Rust code of the executable before main runs
struct PanicInitializer {
    PanicInitializer() { fprime_rust_panic_init(); }
};
const PanicInitializer panicInitializer;

//! Wait forever without using the processor
[[noreturn]] void park() {
    const Fw::TimeInterval period(1, 0);
    while (Os::Task::delay(period) == Os::Task::OP_OK) {
    }
    // The platform has no delay. The volatile read keeps the compiler from removing the loop
    const volatile bool parked = true;
    while (true) {
        static_cast<void>(parked);
    }
}

}  // namespace

extern "C" void fprime_rust_panic(const char* file,
                                  std::size_t fileLength,
                                  U32 line,
                                  const char* message,
                                  std::size_t messageLength) {
    // The end of a long path names the file
    const std::size_t capacity = static_cast<std::size_t>(FW_FIXED_LENGTH_STRING_SIZE);
    if (fileLength > capacity) {
        file += fileLength - capacity;
        fileLength = capacity;
    }
    const int filePrecision = static_cast<int>(fileLength);
    const int messagePrecision = static_cast<int>(FW_MIN(messageLength, capacity));
    Fw::Logger::log("Rust panic: %.*s\n", messagePrecision, message);

#if FW_ASSERT_LEVEL == FW_FILEID_ASSERT
    // Rust sources have no file ID, so the log is the only record of the file
    Fw::Logger::log("Rust panic at %.*s:%" PRIu32 "\n", filePrecision, file, line);
    Fw::SwAssert(static_cast<U32>(0), static_cast<FwSizeType>(line));
#else
    Fw::String fileName;
    (void)fileName.format("%.*s", filePrecision, file);
    Fw::SwAssert(fileName.toChar(), static_cast<FwSizeType>(line));
#endif
    park();
}
