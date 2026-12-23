#ifndef TEST_RUST_HPP
#define TEST_RUST_HPP
#include <Fw/FPrimeBasicTypes.hpp>

//! Calls the test_std crate, which calls back. Returns 25
U32 callStdCrate();

//! Calls the test_no_std crate. Returns 7 for index 1
U32 callNoStdCrate(U32 index);

#endif
