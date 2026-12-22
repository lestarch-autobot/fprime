#include "TestRust/NoStdModule/NoStdModule.hpp"

extern "C" U32 test_no_std_value(U32 index);

U32 callNoStdCrate(U32 index) {
    return test_no_std_value(index);
}
