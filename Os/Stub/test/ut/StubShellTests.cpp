// ======================================================================
// \title Os/Stub/test/ut/StubShellTests.cpp
// \brief tests for the stub implementation of Os::Shell
// ======================================================================
#include <gtest/gtest.h>
#include "Os/Stub/Shell.hpp"

// REQ-OS-SHELL-011: no command ever starts on the stub
TEST(Stub, NothingStarts) {
    Os::Stub::Shell::StubShell shell;
    U8 buffer[8];
    FwSizeType size = sizeof(buffer);
    I32 exit_status = 42;
    ASSERT_EQ(shell.start("echo hi"), Os::ShellInterface::NOT_SUPPORTED);
    ASSERT_EQ(shell.read(Os::ShellInterface::STDOUT, buffer, size, Os::ShellInterface::NO_WAIT),
              Os::ShellInterface::NOT_OPENED);
    ASSERT_EQ(shell.close(exit_status), Os::ShellInterface::NOT_OPENED);
    ASSERT_EQ(exit_status, 42);
    ASSERT_NE(shell.getHandle(), nullptr);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
