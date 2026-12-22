#include "TestRust/StdModule/StdModule.hpp"

extern "C" U32 loadedValue() {
    return callStdCrate();
}
