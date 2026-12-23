#include "TestRust/TestRust.hpp"

extern "C" {
U32 test_std_value();

U32 test_std_callback(U32 value) {
    return value * value;
}
}

U32 callStdCrate() {
    return test_std_value();
}
