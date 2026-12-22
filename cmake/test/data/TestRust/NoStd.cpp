#include <cstdio>
#include "TestRust/NoStdModule/NoStdModule.hpp"

#ifdef TEST_SECOND_LIBRARY
extern "C" U32 second_value(PlatformPointerCastType index);
#endif

int main(int argc, char** argv) {
    (void)printf("no_std %u\n", callNoStdCrate(static_cast<U32>(argc)));
#ifdef TEST_SECOND_LIBRARY
    (void)second_value(static_cast<PlatformPointerCastType>(argc));
#endif
    return 0;
}
