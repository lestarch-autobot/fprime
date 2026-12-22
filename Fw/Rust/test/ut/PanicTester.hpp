// ======================================================================
// \title  PanicTester.hpp
// \author lestarch-autobot
// \brief  runs code that panics in Rust and records the assertion it raises
// ======================================================================
#ifndef FW_RUST_TEST_UT_PANIC_TESTER_HPP
#define FW_RUST_TEST_UT_PANIC_TESTER_HPP

#include <Fw/Types/Assert.hpp>
#include <atomic>
#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <thread>

namespace FwRust {

//! What became of code that was expected to panic
class PanicTester : public Fw::AssertHook {
  public:
    //! Run code that panics on a thread of its own, since a panic does not return, and wait for its assertion. The
    //! thread keeps the returned object alive.
    static std::shared_ptr<PanicTester> run(std::function<void()> code) {
        const std::shared_ptr<PanicTester> tester = std::make_shared<PanicTester>();
        std::future<void> asserted = tester->m_asserted.get_future();
        tester->registerHook();
        std::thread([tester, code] {
            code();
            tester->m_returned = true;
        }).detach();
        tester->m_raised = asserted.wait_for(std::chrono::seconds(10)) == std::future_status::ready;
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

    void doAssert() override { this->m_asserted.set_value(); }

    //! Whether the source file of the assertion has this path or ends with it
    bool fileEndsWith(const std::string& end) const {
        return (this->m_file.size() >= end.size()) &&
               (this->m_file.compare(this->m_file.size() - end.size(), end.size(), end) == 0);
    }

    bool m_raised = false;                //!< An assertion was raised
    std::atomic<bool> m_returned{false};  //!< The code went on after the assertion
    std::string m_file;                   //!< Source file of the assertion
    FwSizeType m_line = 0;                //!< Source line of the assertion

  private:
    std::promise<void> m_asserted;
};

}  // namespace FwRust

#endif  // FW_RUST_TEST_UT_PANIC_TESTER_HPP
