#include <cstdio>
#include "TestRust/TestRust.hpp"

extern "C" U32 second_value(U32 value);

//! Prints what the crates of the executable return
int main(int argc, char** argv) {
#ifdef TEST_STD
    (void)printf("std %u\n", callStdCrate());
#endif
#ifdef TEST_NO_STD
    (void)printf("no_std %u\n", callNoStdCrate(static_cast<U32>(argc)));
#endif
#ifdef TEST_SECOND_LIBRARY
    (void)printf("second %u\n", second_value(static_cast<U32>(argc)));
#endif
    return 0;
}
