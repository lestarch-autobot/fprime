#include <cstdio>
#include "TestRust/NoStdModule/NoStdModule.hpp"
#include "TestRust/StdModule/StdModule.hpp"

int main() {
    (void)printf("std %u no_std %u\n", callStdCrate(), callNoStdCrate(1));
    return 0;
}
