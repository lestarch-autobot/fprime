// ======================================================================
// \title Os/test/ut/implementations/UtShell.hpp
// \brief TEST ONLY: Os::Shell implementation selected in unit test builds
// ======================================================================
#ifndef OS_TEST_UT_IMPLEMENTATIONS_UTSHELL_HPP_
#define OS_TEST_UT_IMPLEMENTATIONS_UTSHELL_HPP_

#include <Os/Interfaces/ShellInterface.hpp>
#include "config/ShellSelection.hpp"

namespace Os {
namespace Ut {
namespace Shell {

//! \brief TEST ONLY: wraps the selected Os::Shell implementation so that unit tests may intercept its calls
//!
//! Each call is forwarded to the installed `Os::Test::ShellTestInterceptor`, or directly to the wrapped
//! implementation (`Os::Selected::Shell`) when no interceptor is installed.
class UtShell : public ShellInterface {
  public:
    UtShell();
    ~UtShell() override;

    Status start(const CHAR* command) override;
    Status read(Stream stream, U8* buffer, FwSizeType& size, WaitType wait) override;
    Status close(I32& exit_status) override;
    ShellHandle* getHandle() override;

  private:
    Os::Selected::Shell m_real;  //!< Implementation selected for non-test builds
};

}  // namespace Shell
}  // namespace Ut
}  // namespace Os

#endif  // OS_TEST_UT_IMPLEMENTATIONS_UTSHELL_HPP_
