// ======================================================================
// \title Os/Stub/Shell.hpp
// \brief stub implementation for Os::Shell, header and test definitions
// ======================================================================
#ifndef OS_STUB_SHELL_HPP
#define OS_STUB_SHELL_HPP

#include <Os/Interfaces/ShellInterface.hpp>

namespace Os {
namespace Stub {
namespace Shell {

//! ShellHandle class definition for stub implementations.
struct StubShellHandle : public ShellHandle {};

//! \brief stub implementation of Os::ShellInterface, for platforms without a command interpreter
//!
//! No command ever starts: `start` returns NOT_SUPPORTED, `read` and `close` return NOT_OPENED.
class StubShell : public ShellInterface {
  public:
    //! \brief constructor
    StubShell() = default;

    //! \brief destructor
    ~StubShell() override = default;

    //! \brief start a command: not supported
    //! \return NOT_SUPPORTED
    Status start(const CHAR* command) override;

    //! \brief read output: no command is ever started
    //! \return NOT_OPENED
    Status read(Stream stream, U8* buffer, FwSizeType& size, WaitType wait) override;

    //! \brief close: no command is ever started
    //! \return NOT_OPENED
    Status close(I32& exit_status) override;

    //! \brief returns the raw shell handle
    //! \return raw shell handle
    ShellHandle* getHandle() override;

  private:
    StubShellHandle m_handle;  //!< Handle for StubShell
};

}  // namespace Shell
}  // namespace Stub
}  // namespace Os

#endif  // OS_STUB_SHELL_HPP
