#include "TestRust/TestRust.hpp"

extern "C" U32 loadedValue() {
    return callStdCrate();
}
