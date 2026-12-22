#include <cstdio>
#include "TestRust/StdModule/StdModule.hpp"

int main() {
    (void)printf("std %u\n", callStdCrate());
    return 0;
}
