// ======================================================================
// \title  PanicTester.hpp
// \author lestarch-autobot
// \brief  runs code that panics in Rust and records the assertion it raises
// ======================================================================
#ifndef FW_RUST_TEST_UT_PANIC_TESTER_HPP
#define FW_RUST_TEST_UT_PANIC_TESTER_HPP

#include <Fw/Types/Assert.hpp>
#include <Os/test/ut/interceptors/TaskTestInterceptor.hpp>
#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <thread>

namespace FwRust {

//! What became of code that was expected to panic
class PanicTester : public Fw::AssertHook {
  public:
    //! Run code that panics on a thread of its own, since a panic does not return, until that thread waits forever.
    //! The thread keeps the returned object alive.
    static std::shared_ptr<PanicTester> run(std::function<void()> code) {
        const std::shared_ptr<PanicTester> tester = std::make_shared<PanicTester>();
        ParkInterceptor interceptor(tester);
        tester->registerHook();
        std::thread([tester, code] {
            tester->m_thread = std::this_thread::get_id();
            code();
            tester->m_returned = true;
        }).detach();
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while ((!tester->m_parked) && (std::chrono::steady_clock::now() < deadline)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        tester->deregisterHook();
        return tester;
    }

    void reportAssert(FILE_NAME_ARG file,
                      FwSizeType lineNo,
                      FwSizeType numArgs,
                      FwAssertArgType arg1,
                      FwAssertArgType arg2,
                      FwAssertArgType arg3,
                      FwAssertArgType arg4,
                      FwAssertArgType arg5,
                      FwAssertArgType arg6) override {
#if FW_ASSERT_LEVEL != FW_FILEID_ASSERT
        this->m_file = file;
#endif
        this->m_line = lineNo;
    }

    void doAssert() override { this->m_raised = true; }

    //! Whether the source file of the assertion has this path or ends with it
    bool fileEndsWith(const std::string& end) const {
        return (this->m_file.size() >= end.size()) &&
               (this->m_file.compare(this->m_file.size() - end.size(), end.size(), end) == 0);
    }

    std::atomic<bool> m_raised{false};    //!< An assertion was raised
    std::atomic<bool> m_returned{false};  //!< The code went on after the assertion
    std::atomic<bool> m_parked{false};    //!< The thread waits, and will not run again
    std::string m_file;                   //!< Source file of the assertion
    FwSizeType m_line = 0;                //!< Source line of the assertion

  private:
    //! Holds the panicked thread in its first delay, where it uses no object that the end of the process destroys
    class ParkInterceptor : public Os::Test::TaskTestInterceptor {
      public:
        explicit ParkInterceptor(const std::shared_ptr<PanicTester>& tester) : m_tester(tester) {}

        Status _delay(Os::TaskInterface& real, const Fw::TimeInterval& interval) override {
            const std::shared_ptr<PanicTester> tester = this->m_tester;
            if (std::this_thread::get_id() != tester->m_thread) {
                return TaskTestInterceptor::_delay(real, interval);
            }
            tester->m_parked = true;
            while (true) {
                std::this_thread::sleep_for(std::chrono::hours(1));
            }
        }

      private:
        const std::shared_ptr<PanicTester> m_tester;
    };

    std::atomic<std::thread::id> m_thread{std::thread::id()};
};

}  // namespace FwRust

#endif  // FW_RUST_TEST_UT_PANIC_TESTER_HPP
