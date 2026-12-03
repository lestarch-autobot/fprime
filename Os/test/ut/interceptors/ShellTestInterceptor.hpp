// ======================================================================
// \title Os/test/ut/interceptors/ShellTestInterceptor.hpp
// \brief TEST ONLY: interface used by unit tests to intercept Os::Shell calls
//
// This interface is for unit testing only. It works with Os::Ut::Shell::UtShell, the Os::Shell implementation
// selected in unit test builds (BUILD_UT), and has no effect in any other build. Do not use it in flight code.
// ======================================================================
#ifndef OS_TEST_UT_INTERCEPTORS_SHELLTESTINTERCEPTOR_HPP_
#define OS_TEST_UT_INTERCEPTORS_SHELLTESTINTERCEPTOR_HPP_

#include <Os/Interfaces/ShellInterface.hpp>
#include <Os/test/ut/interceptors/TestInterceptor.hpp>

namespace Os {
namespace Test {

//! \brief TEST ONLY: intercepts the calls made on every Os::Shell in a unit test build
//!
//! Each function mirrors the `ShellInterface` function of the same name with one extra first argument, `real`: the
//! implementation a non-test build would have used, belonging to the `Os::Shell` on which the call was made.
//! Functions that are not overridden pass through to `real`; the lifetime notifications do nothing unless
//! overridden. See Os/test/ut/interceptors/TestInterceptor.hpp for installation and threading rules.
class ShellTestInterceptor : public ShellUserInterface, public TestInterceptor<ShellTestInterceptor> {
  public:
    ShellTestInterceptor() = default;
    virtual ~ShellTestInterceptor() = default;

    //! \brief notification: an Os::Shell implementation was constructed
    virtual void constructed(ShellInterface& real);

    //! \brief notification: an Os::Shell implementation is being destroyed
    virtual void destructed(ShellInterface& real);

    //! \brief intercept `ShellInterface::start`
    virtual Status start(ShellInterface& real, const CHAR* command);

    //! \brief intercept `ShellInterface::read`
    virtual Status read(ShellInterface& real, Stream stream, U8* buffer, FwSizeType& size, WaitType wait);

    //! \brief intercept `ShellInterface::close`
    virtual Status close(ShellInterface& real, I32& exit_status);

    //! \brief intercept `ShellInterface::getHandle`
    virtual ShellHandle* getHandle(ShellInterface& real);
};

}  // namespace Test
}  // namespace Os

#endif  // OS_TEST_UT_INTERCEPTORS_SHELLTESTINTERCEPTOR_HPP_
