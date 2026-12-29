// ======================================================================
// \title  PanicTest.cpp
// \author lestarch-autobot
// \brief  tests of the handling of Rust panics
//
// Built into two executables: one whose Rust archive holds the Rust standard library, and one whose archive does not.
// ======================================================================
#include <gtest/gtest.h>
#include <Fw/Logger/Logger.hpp>
#include <Fw/Rust/Panic.hpp>
#include <Fw/Rust/test/ut/PanicTester.hpp>
#include <Fw/Types/String.hpp>
#include <limits>

extern "C" {
extern const U32 FPRIME_RUST_TEST_PANIC_LINE;
void fprime_rust_test_panic(U32 value);
}

namespace {

using FwRust::PanicTester;

//! Keeps what is logged
class RecordingLogger : public Fw::Logger {
  public:
    RecordingLogger() { Fw::Logger::registerLogger(this); }
    ~RecordingLogger() override { Fw::Logger::registerLogger(nullptr); }
    void writeMessage(const Fw::ConstStringBase& message) override { this->m_text += message.toChar(); }
    std::string m_text;
};

#ifdef __ELF__
//! A panic in a static initializer. Its file is linked before Fw/Rust, whose initializer must run first nevertheless
const std::shared_ptr<PanicTester> earlyPanic = PanicTester::run([] { fprime_rust_test_panic(0); });
#endif

}  // namespace

// Let an allocation fail as it does without a sanitizer
extern "C" const char* __asan_default_options() {
    return "allocator_may_return_null=1";
}
extern "C" const char* __tsan_default_options() {
    return "allocator_may_return_null=1";
}

// Requirement: FW-RUST-001, FW-RUST-002
TEST(RustPanic, RaisesAssertionAtRustLocation) {
    RecordingLogger logger;
    const std::shared_ptr<PanicTester> panic = PanicTester::run([] { fprime_rust_test_panic(42); });
    ASSERT_TRUE(panic->m_raised);
    EXPECT_TRUE(panic->fileEndsWith("_std/src/lib.rs")) << panic->m_file;
    EXPECT_EQ(panic->m_line, FPRIME_RUST_TEST_PANIC_LINE);
    EXPECT_NE(logger.m_text.find("std value 42"), std::string::npos) << logger.m_text;
}

// Requirement: FW-RUST-003
TEST(RustPanic, ParksThreadAndLeavesOthersRunning) {
    const std::shared_ptr<PanicTester> first = PanicTester::run([] { fprime_rust_test_panic(1); });
    const std::shared_ptr<PanicTester> second = PanicTester::run([] { fprime_rust_test_panic(2); });
    EXPECT_TRUE(first->m_raised);
    EXPECT_TRUE(first->m_parked);
    EXPECT_FALSE(first->m_returned);
    EXPECT_TRUE(second->m_raised);
    EXPECT_TRUE(second->m_parked);
    EXPECT_FALSE(second->m_returned);
}

#ifdef __ELF__
// Requirement: FW-RUST-001, FW-RUST-003
TEST(RustPanic, IsRaisedDuringStaticInitialization) {
    EXPECT_TRUE(earlyPanic->m_parked);
    EXPECT_EQ(earlyPanic->m_line, FPRIME_RUST_TEST_PANIC_LINE);
}
#endif

#ifdef FW_RUST_TEST_STD
extern "C" void fprime_rust_test_allocate(std::size_t size);

// Requirement: FW-RUST-002, FW-RUST-003
TEST(RustPanic, FailedAllocationIsRaised) {
    RecordingLogger logger;
    fprime_rust_test_allocate(16);
    const std::shared_ptr<PanicTester> panic =
        PanicTester::run([] { fprime_rust_test_allocate(std::numeric_limits<std::size_t>::max() / 4); });
    EXPECT_TRUE(panic->m_raised);
    EXPECT_TRUE(panic->m_parked);
    EXPECT_NE(logger.m_text.find("bytes failed"), std::string::npos) << logger.m_text;
}
#endif

#ifndef NDEBUG
// Requirement: FW-RUST-001, FW-RUST-002
TEST(RustPanicDeathTest, TerminatesWithoutAssertHook) {
    EXPECT_DEATH(fprime_rust_test_panic(42), "Rust panic: (no_)?std value 42(.|\n)*_std/src/lib.rs");
}
#endif

// Requirement: FW-RUST-001
TEST(RustPanic, LongFileNameKeepsItsEnd) {
    const std::string file = std::string(2 * FW_FIXED_LENGTH_STRING_SIZE, 'x') + "/component.rs";
    const std::shared_ptr<PanicTester> panic =
        PanicTester::run([file] { fprime_rust_panic(file.data(), file.size(), 7, "", 0); });
    ASSERT_TRUE(panic->m_raised);
    EXPECT_TRUE(panic->fileEndsWith("x/component.rs")) << panic->m_file;
    EXPECT_EQ(panic->m_file.size(), static_cast<std::size_t>(FW_FIXED_LENGTH_STRING_SIZE));
    EXPECT_EQ(panic->m_line, 7);
}

// Requirement: FW-RUST-002
TEST(RustPanic, ReadsOnlyTheGivenLengths) {
    RecordingLogger logger;
    const std::shared_ptr<PanicTester> panic = PanicTester::run([] { fprime_rust_panic("a.rsXX", 4, 1, "textYY", 4); });
    ASSERT_TRUE(panic->m_raised);
    EXPECT_EQ(panic->m_file, "a.rs");
    EXPECT_EQ(logger.m_text, "Rust panic: text\n");
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
