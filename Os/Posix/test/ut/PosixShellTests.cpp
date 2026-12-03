// ======================================================================
// \title Os/Posix/test/ut/PosixShellTests.cpp
// \brief tests for posix implementation for Os::Shell
//
// Each test names the Os::Shell requirement (REQ-OS-SHELL-nnn) it verifies.
// ======================================================================
#include <dirent.h>
#include <fcntl.h>
#include <gtest/gtest.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <thread>
#include "Os/Posix/Shell.hpp"
#include "Os/Shell.hpp"
#include "Os/test/ut/interceptors/ShellTestInterceptor.hpp"

namespace {

using Clock = std::chrono::steady_clock;

// Counts allocations made while armed (REQ-OS-SHELL-009)
bool s_counting = false;
U32 s_allocations = 0;

//! Drain one stream with WAIT reads of the given chunk size. Bounded by max_reads.
std::string drain(Os::Shell& shell, Os::Shell::Stream stream, FwSizeType chunk = 128, U32 max_reads = 100000) {
    std::string output;
    U8 buffer[256];
    EXPECT_LE(chunk, sizeof(buffer));
    for (U32 i = 0; i < max_reads; i++) {
        FwSizeType size = chunk;
        const Os::Shell::Status status = shell.read(stream, buffer, size, Os::Shell::WAIT);
        EXPECT_EQ(status, Os::Shell::OP_OK);
        if ((status != Os::Shell::OP_OK) || (size == 0)) {
            return output;
        }
        output.append(reinterpret_cast<const char*>(buffer), static_cast<size_t>(size));
    }
    ADD_FAILURE() << "stream did not end";
    return output;
}

//! Number of descriptors open in this process
U32 openDescriptors() {
    U32 count = 0;
    for (int descriptor = 0; descriptor < 1024; descriptor++) {
        count += (::fcntl(descriptor, F_GETFD) != -1) ? 1 : 0;
    }
    return count;
}

//! Wait (bounded) until a process no longer exists
bool gone(pid_t pid, U32 timeout_ms = 1000) {
    for (U32 waited = 0; waited <= timeout_ms; waited += 10) {
        if ((::kill(pid, 0) == -1) && (errno == ESRCH)) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}

I64 elapsedMs(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
}

}  // namespace

void* operator new(std::size_t size) {
    if (s_counting) {
        s_allocations++;
    }
    void* memory = std::malloc(size);
    if (memory == nullptr) {
        std::abort();
    }
    return memory;
}
void operator delete(void* memory) noexcept {
    std::free(memory);
}
void operator delete(void* memory, std::size_t) noexcept {
    std::free(memory);
}

// REQ-OS-SHELL-001, 006: start, read back, exit status 0
TEST(Nominal, EchoAndClose) {
    Os::Shell shell;
    I32 exit_status = -1;
    ASSERT_EQ(shell.start("echo hi"), Os::Shell::OP_OK);
    ASSERT_EQ(drain(shell, Os::Shell::STDOUT), "hi\n");
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_EQ(exit_status, 0);
}

// REQ-OS-SHELL-002, 021: streams are separate and independent
TEST(Nominal, StreamsAreIndependent) {
    Os::Shell shell;
    I32 exit_status = -1;
    ASSERT_EQ(shell.start("echo out; echo err 1>&2; echo out2"), Os::Shell::OP_OK);
    ASSERT_EQ(drain(shell, Os::Shell::STDERR), "err\n");
    ASSERT_EQ(drain(shell, Os::Shell::STDOUT), "out\nout2\n");
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_EQ(exit_status, 0);
}

// REQ-OS-SHELL-003: output larger than the buffer is read in chunks without loss
TEST(Nominal, ChunkedLargeOutput) {
    Os::Shell shell;
    I32 exit_status = -1;
    ASSERT_EQ(shell.start("i=0; while [ $i -lt 1000 ]; do echo 123456789; i=$((i+1)); done"), Os::Shell::OP_OK);
    const std::string output = drain(shell, Os::Shell::STDOUT, 128);
    ASSERT_EQ(output.size(), 10000U);
    for (size_t i = 0; i < output.size(); i += 10) {
        ASSERT_EQ(output.compare(i, 10, "123456789\n"), 0) << "at " << i;
    }
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_EQ(exit_status, 0);
}

// REQ-OS-SHELL-004: end of stream is sticky, and is reached when the interpreter exits although a descendant
// still holds the stream
TEST(Nominal, EndOfStream) {
    Os::Shell shell;
    U8 buffer[16];
    I32 exit_status = -1;
    ASSERT_EQ(shell.start("echo a; sleep 2 &"), Os::Shell::OP_OK);
    const Clock::time_point start = Clock::now();
    ASSERT_EQ(drain(shell, Os::Shell::STDOUT), "a\n");
    ASSERT_LT(elapsedMs(start), 1000);
    FwSizeType size = sizeof(buffer);
    ASSERT_EQ(shell.read(Os::Shell::STDOUT, buffer, size, Os::Shell::WAIT), Os::Shell::OP_OK);
    ASSERT_EQ(size, 0U);
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_EQ(exit_status, 0);
    ASSERT_LT(elapsedMs(start), 1000);
}

// REQ-OS-SHELL-004: bytes written after the stream ended are discarded
TEST(Nominal, LateOutputDiscarded) {
    Os::Shell shell;
    U8 buffer[16];
    I32 exit_status = -1;
    ASSERT_EQ(shell.start("(sleep 0.3; echo late) &"), Os::Shell::OP_OK);
    ASSERT_EQ(drain(shell, Os::Shell::STDOUT), "");
    std::this_thread::sleep_for(std::chrono::milliseconds(600));
    FwSizeType size = sizeof(buffer);
    ASSERT_EQ(shell.read(Os::Shell::STDOUT, buffer, size, Os::Shell::NO_WAIT), Os::Shell::OP_OK);
    ASSERT_EQ(size, 0U);
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
}

// REQ-OS-SHELL-005, 005a: WAIT blocks for the first byte, NO_WAIT reports WOULD_BLOCK
TEST(Nominal, WaitAndNoWait) {
    Os::Shell shell;
    U8 buffer[16];
    I32 exit_status = -1;
    ASSERT_EQ(shell.start("sleep 0.3; echo x"), Os::Shell::OP_OK);
    FwSizeType size = sizeof(buffer);
    ASSERT_EQ(shell.read(Os::Shell::STDOUT, buffer, size, Os::Shell::NO_WAIT), Os::Shell::WOULD_BLOCK);
    ASSERT_EQ(size, 0U);
    size = sizeof(buffer);
    ASSERT_EQ(shell.read(Os::Shell::STDOUT, buffer, size, Os::Shell::WAIT), Os::Shell::OP_OK);
    ASSERT_EQ(size, 2U);
    ASSERT_EQ(buffer[0], 'x');
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);

    ASSERT_EQ(shell.start("echo y; sleep 5"), Os::Shell::OP_OK);
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    size = sizeof(buffer);
    ASSERT_EQ(shell.read(Os::Shell::STDOUT, buffer, size, Os::Shell::NO_WAIT), Os::Shell::OP_OK);
    ASSERT_EQ(size, 2U);
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
}

// REQ-OS-SHELL-006, 006a: exit status and signal termination
TEST(Nominal, ExitStatus) {
    Os::Shell shell;
    I32 exit_status = 0;
    ASSERT_EQ(shell.start("exit 7"), Os::Shell::OP_OK);
    ASSERT_EQ(drain(shell, Os::Shell::STDOUT), "");
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_EQ(exit_status, 7);
    ASSERT_EQ(shell.start("kill -TERM $$"), Os::Shell::OP_OK);
    ASSERT_EQ(drain(shell, Os::Shell::STDOUT), "");
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_EQ(exit_status, -SIGTERM);
    ASSERT_EQ(shell.start("kill -9 $$"), Os::Shell::OP_OK);
    ASSERT_EQ(drain(shell, Os::Shell::STDOUT), "");
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_EQ(exit_status, -SIGKILL);
}

// REQ-OS-SHELL-001a: a command or interpreter argument that cannot be executed reports 127 through close
TEST(OffNominal, NotExecutable) {
    Os::Shell shell;
    I32 exit_status = 0;
    ASSERT_EQ(shell.start("nonexistent_cmd_xyz"), Os::Shell::OP_OK);
    ASSERT_EQ(drain(shell, Os::Shell::STDOUT), "");
    ASSERT_NE(drain(shell, Os::Shell::STDERR), "");
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_EQ(exit_status, 127);
    // Larger than any platform argument limit: exec fails with E2BIG
    static char huge[4 * 1024 * 1024];
    (void)std::memset(huge, 'a', sizeof(huge) - 1);
    huge[sizeof(huge) - 1] = '\0';
    ASSERT_EQ(shell.start(huge), Os::Shell::OP_OK);
    ASSERT_EQ(drain(shell, Os::Shell::STDOUT), "");
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_EQ(exit_status, 127);
}

// REQ-OS-SHELL-006b, 016: close kills a running command that ignores SIGTERM, and its children, within 1 s
TEST(Nominal, CloseKillsProcessGroup) {
    Os::Shell shell;
    I32 exit_status = 0;
    ASSERT_EQ(shell.start("trap '' TERM; sleep 100 & echo $!; wait"), Os::Shell::OP_OK);
    U8 buffer[32];
    FwSizeType size = sizeof(buffer) - 1;
    ASSERT_EQ(shell.read(Os::Shell::STDOUT, buffer, size, Os::Shell::WAIT), Os::Shell::OP_OK);
    buffer[size] = 0;
    const pid_t child = static_cast<pid_t>(std::atoi(reinterpret_cast<const char*>(buffer)));
    ASSERT_GT(child, 1);
    ASSERT_EQ(::kill(child, 0), 0);
    const Clock::time_point start = Clock::now();
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_LT(elapsedMs(start), 1000);
    ASSERT_EQ(exit_status, -SIGKILL);
    ASSERT_TRUE(gone(child));
}

// REQ-OS-SHELL-016: the group is killed although the interpreter already exited
TEST(Nominal, CloseKillsGroupAfterInterpreterExit) {
    Os::Shell shell;
    I32 exit_status = -1;
    ASSERT_EQ(shell.start("sleep 100 >/dev/null 2>&1 & echo $!; exit 0"), Os::Shell::OP_OK);
    const pid_t child = static_cast<pid_t>(std::atoi(drain(shell, Os::Shell::STDOUT).c_str()));
    ASSERT_GT(child, 1);
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_EQ(exit_status, 0);
    ASSERT_TRUE(gone(child));
}

// REQ-OS-SHELL-006b: a command blocked writing output is killed
TEST(Nominal, CloseBlockedWriter) {
    Os::Shell shell;
    I32 exit_status = 0;
    ASSERT_EQ(shell.start("while :; do echo yyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyy; done"),
              Os::Shell::OP_OK);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_LT(exit_status, 0);
}

// REQ-OS-SHELL-007, 008, 013, 015: state and argument errors, handle reuse
TEST(OffNominal, StateErrors) {
    Os::Shell shell;
    U8 buffer[16];
    FwSizeType size = sizeof(buffer);
    I32 exit_status = 42;
    ASSERT_EQ(shell.read(Os::Shell::STDOUT, buffer, size, Os::Shell::WAIT), Os::Shell::NOT_OPENED);
    ASSERT_EQ(shell.close(exit_status), Os::Shell::NOT_OPENED);
    ASSERT_EQ(exit_status, 42);
    ASSERT_EQ(shell.start("echo one"), Os::Shell::OP_OK);
    ASSERT_EQ(shell.start("echo two"), Os::Shell::INVALID_STATE);
    size = 0;
    ASSERT_EQ(shell.read(Os::Shell::STDOUT, buffer, size, Os::Shell::WAIT), Os::Shell::INVALID_ARGUMENT);
    ASSERT_EQ(drain(shell, Os::Shell::STDOUT), "one\n");
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_EQ(exit_status, 0);
    ASSERT_EQ(shell.close(exit_status), Os::Shell::NOT_OPENED);
    size = sizeof(buffer);
    ASSERT_EQ(shell.read(Os::Shell::STDERR, buffer, size, Os::Shell::NO_WAIT), Os::Shell::NOT_OPENED);
    ASSERT_EQ(shell.start("echo three; exit 3"), Os::Shell::OP_OK);
    ASSERT_EQ(drain(shell, Os::Shell::STDOUT), "three\n");
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_EQ(exit_status, 3);
}

// REQ-OS-SHELL-010, 015: programming errors assert
TEST(OffNominal, Asserts) {
    Os::Shell shell;
    U8 buffer[4];
    FwSizeType size = sizeof(buffer);
    ASSERT_DEATH(shell.start(nullptr), "Shell.hpp");
    ASSERT_DEATH(shell.read(Os::Shell::STDOUT, nullptr, size, Os::Shell::WAIT), "Shell.hpp");
    ASSERT_DEATH(shell.read(Os::Shell::MAX_STREAM, buffer, size, Os::Shell::WAIT), "Shell.hpp");
    ASSERT_DEATH(shell.read(Os::Shell::STDOUT, buffer, size, Os::Shell::MAX_WAIT_TYPE), "Shell.hpp");
}

// REQ-OS-SHELL-010: the command string is opaque
TEST(Nominal, OpaqueCommand) {
    Os::Shell shell;
    I32 exit_status = -1;
    ASSERT_EQ(shell.start("printf '%s' \"a b\" ';' '$HOME' | tr -d '\\n'"), Os::Shell::OP_OK);
    ASSERT_EQ(drain(shell, Os::Shell::STDOUT), "a b;$HOME");
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_EQ(shell.start(""), Os::Shell::OP_OK);
    ASSERT_EQ(drain(shell, Os::Shell::STDOUT), "");
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_EQ(exit_status, 0);
}

// REQ-OS-SHELL-006c, 009: many cycles leave no descriptor, no zombie, and allocate nothing
TEST(Nominal, NoLeaksNoAllocation) {
    Os::Shell shell;
    U8 buffer[16];
    const U32 before = openDescriptors();
    s_allocations = 0;
    s_counting = true;
    for (U32 i = 0; i < 200; i++) {
        I32 exit_status = -1;
        FwSizeType size = sizeof(buffer);
        if ((shell.start("echo hi") != Os::Shell::OP_OK) ||
            (shell.read(Os::Shell::STDOUT, buffer, size, Os::Shell::WAIT) != Os::Shell::OP_OK) || (size != 3) ||
            (shell.close(exit_status) != Os::Shell::OP_OK)) {
            s_counting = false;
            FAIL() << "cycle " << i;
        }
    }
    s_counting = false;
    ASSERT_EQ(s_allocations, 0U);
    ASSERT_EQ(openDescriptors(), before);
    ASSERT_EQ(::waitpid(-1, nullptr, WNOHANG), -1);
    ASSERT_EQ(errno, ECHILD);
}

// REQ-OS-SHELL-014: destruction closes a running command
TEST(Nominal, DestructorCloses) {
    const U32 before = openDescriptors();
    pid_t interpreter = -1;
    {
        Os::Shell shell;
        ASSERT_EQ(shell.start("sleep 100"), Os::Shell::OP_OK);
        interpreter = static_cast<Os::Posix::Shell::PosixShellHandle*>(shell.getHandle())->m_pid;
        ASSERT_EQ(::kill(interpreter, 0), 0);
    }
    ASSERT_TRUE(gone(interpreter));
    ASSERT_EQ(openDescriptors(), before);
}

// REQ-OS-SHELL-017: the command sees only its standard descriptors
TEST(Nominal, NoInheritedDescriptors) {
    const int spare = ::open("/dev/null", O_RDONLY);  // Deliberately not close-on-exec
    ASSERT_GE(spare, 0);
    Os::Shell shell;
    I32 exit_status = -1;
    // Counts the descriptors above standard error that the interpreter itself holds open
    ASSERT_EQ(
        shell.start("n=0; for d in 3 4 5 6 7 8 9; do if (: <&$d) 2>/dev/null; then n=$((n+1)); fi; done; echo $n"),
        Os::Shell::OP_OK);
    ASSERT_EQ(drain(shell, Os::Shell::STDOUT), "0\n");
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    (void)::close(spare);
}

// REQ-OS-SHELL-018: standard input is at end-of-file
TEST(Nominal, StdinIsEmpty) {
    Os::Shell shell;
    I32 exit_status = -1;
    const Clock::time_point start = Clock::now();
    ASSERT_EQ(shell.start("cat"), Os::Shell::OP_OK);
    ASSERT_EQ(drain(shell, Os::Shell::STDOUT), "");
    ASSERT_LT(elapsedMs(start), 1000);
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    ASSERT_EQ(exit_status, 0);
}

// REQ-OS-SHELL-019: two shells run concurrently and independently
TEST(Nominal, TwoShells) {
    Os::Shell first;
    Os::Shell second;
    I32 first_status = -1;
    I32 second_status = -1;
    ASSERT_EQ(first.start("sleep 0.3; echo A; exit 1"), Os::Shell::OP_OK);
    ASSERT_EQ(second.start("echo B; exit 2"), Os::Shell::OP_OK);
    ASSERT_EQ(drain(second, Os::Shell::STDOUT), "B\n");
    ASSERT_EQ(drain(first, Os::Shell::STDOUT), "A\n");
    ASSERT_EQ(first.close(first_status), Os::Shell::OP_OK);
    ASSERT_EQ(second.close(second_status), Os::Shell::OP_OK);
    ASSERT_EQ(first_status, 1);
    ASSERT_EQ(second_status, 2);
}

// REQ-OS-SHELL-020, 022: environment and working directory are inherited; the interpreter is /bin/sh
TEST(Nominal, EnvironmentAndInterpreter) {
    Os::Shell shell;
    I32 exit_status = -1;
    char cwd[1024];
    ASSERT_NE(::getcwd(cwd, sizeof(cwd)), nullptr);
    ASSERT_EQ(::setenv("OS_SHELL_UT_VARIABLE", "inherited", 1), 0);
    ASSERT_EQ(shell.start("pwd -P; echo $OS_SHELL_UT_VARIABLE; echo $0"), Os::Shell::OP_OK);
    const std::string output = drain(shell, Os::Shell::STDOUT);
    ASSERT_EQ(shell.close(exit_status), Os::Shell::OP_OK);
    char real_cwd[1024];
    ASSERT_NE(::realpath(cwd, real_cwd), nullptr);
    ASSERT_EQ(output, std::string(real_cwd) + "\ninherited\nsh\n");
    ASSERT_STREQ(Os::Posix::Shell::INTERPRETER_PATH, "/bin/sh");
}

// A unit test may replace the behavior of every Os::Shell (e.g. for the tests of a component using it)
TEST(Interceptor, ReplacesCalls) {
    class Refuser : public Os::Test::ShellTestInterceptor {
      public:
        Status start(Os::ShellInterface& real, const CHAR* command) override { return NO_MORE_RESOURCES; }
    };
    Refuser refuser;
    Os::Shell shell;
    ASSERT_EQ(shell.start("echo hi"), Os::Shell::NO_MORE_RESOURCES);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
