// ======================================================================
// \title  Panic.hpp
// \author lestarch-autobot
// \brief  hpp file for the handling of Rust panics
//
// \copyright
// Copyright 2026, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
// ======================================================================
#ifndef FW_RUST_PANIC_HPP
#define FW_RUST_PANIC_HPP

#include <Fw/FPrimeBasicTypes.hpp>
#include <cstddef>

//! \brief raise a Rust panic as an F Prime assertion
//!
//! Called by the `fprime_panic` crate for every panic in an executable's Rust code. The panic is logged with its
//! message and raised as an assertion at its Rust source location, so the registered Fw::AssertHook handles it as it
//! does an FW_ASSERT. FW_ASSERT_LEVEL does not switch this off: unlike a failed FW_ASSERT, a panic has no code to
//! continue with.
//!
//! This function never returns. A Rust panic cannot be resumed, so once the hook has returned the calling thread waits
//! forever, holding whatever it had locked.
//!
//! \param file: path of the Rust source file, not null-terminated
//! \param fileLength: length of file
//! \param line: line of the panic
//! \param message: panic message, not null-terminated
//! \param messageLength: length of message
extern "C" [[noreturn]] void fprime_rust_panic(const char* file,
                                               std::size_t fileLength,
                                               U32 line,
                                               const char* message,
                                               std::size_t messageLength);

#endif  // FW_RUST_PANIC_HPP
