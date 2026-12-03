// ======================================================================
// \title Os/Shell.hpp
// \brief common function definitions for Os::Shell
// ======================================================================
#ifndef Os_Shell_hpp_
#define Os_Shell_hpp_

#include <Fw/FPrimeBasicTypes.hpp>
#include <Fw/Types/Assert.hpp>
#include <Os/Interfaces/ShellUserInterface.hpp>
#include <Os/Os.hpp>
// Os::Shell is optional: this header is supplied by the Os::Shell implementation chosen by the platform
// (CHOOSES_IMPLEMENTATIONS Os_Shell_<implementation> in register_fprime_config). A platform that chooses none
// has no Os::Shell, and code including this file does not compile on it.
#include "config/ShellSelection.hpp"
#ifdef BUILD_UT
#include <Os/test/ut/implementations/UtShell.hpp>
#endif

namespace Os {

template <typename T>
class ShellCommon;

#ifdef BUILD_UT
//! \brief Os::Shell in unit test builds: wraps the implementation selected in config/ShellSelection.hpp in the
//! test-only UtShell, so that tests may intercept its calls
using Shell = ShellCommon<Ut::Shell::UtShell>;
#else
//! \brief Os::Shell: the common class on the implementation selected in config/ShellSelection.hpp
using Shell = ShellCommon<Selected::Shell>;
#endif

//! \brief runs one command at a time in the platform command interpreter and reads back its output
//!
//! Usage: `start` a command, `read` its standard output and standard error into caller-supplied buffers until each
//! stream ends (OP_OK with size 0), then `close` to obtain the exit status. `close` stops a command that is still
//! running, which is how a caller enforces a timeout. No function allocates memory.
//!
//! The two streams are independent OS channels of limited capacity. A command that fills one stream while the caller
//! blocks (WAIT) on the other never progresses: callers that need both streams should alternate NO_WAIT reads.
//!
//! One instance must not be used from more than one thread at a time. Separate instances are independent.
template <typename T>
class ShellCommon final : public ShellUserInterface {
  public:
    //! \brief Default constructor
    ShellCommon() = default;

    //! \brief Destructor: has the effect of `close` when a command is started
    ~ShellCommon() = default;

    //! \brief a shell owns a running command and cannot be copied
    ShellCommon(const ShellCommon& other) = delete;

    //! \brief a shell owns a running command and cannot be copied
    ShellCommon& operator=(const ShellCommon& other) = delete;

    //! \brief start a command in the platform command interpreter
    //!
    //! The command string is opaque: it is neither parsed nor filtered, and its content never asserts.
    //!
    //! \param command: NUL-terminated command string. nullptr asserts.
    //! \return OP_OK when started, INVALID_STATE when a command is already started (it is left unaffected),
    //!         NO_MORE_RESOURCES when an OS resource limit was reached, NOT_SUPPORTED when the platform has no
    //!         shell, OTHER_ERROR otherwise
    Status start(const CHAR* command);

    //! \brief read output of the started command into a caller-supplied buffer
    //!
    //! Copies at most `size` bytes of the selected stream into `buffer`, and sets `size` to the count copied.
    //! OP_OK with a `size` of 0 means, and only means, that the stream has ended. A stream that ended stays ended.
    //! Unlike Os::File::read, WAIT returns as soon as at least one byte was read.
    //!
    //! \param stream: stream to read. A non-enumerated value asserts.
    //! \param buffer: destination of the output. nullptr asserts.
    //! \param size: (in) capacity of buffer, (out) bytes copied
    //! \param wait: WAIT or NO_WAIT. A non-enumerated value asserts.
    //! \return OP_OK, WOULD_BLOCK (NO_WAIT, no output available, stream not ended), NOT_OPENED when no command
    //!         is started, INVALID_ARGUMENT when size is 0, OTHER_ERROR otherwise
    Status read(Stream stream, U8* buffer, FwSizeType& size, WaitType wait);

    //! \brief stop the command when it is still running, release its resources and report its exit status
    //!
    //! \param exit_status: (out) exit status of the command (0-255), or the negative of the number of the signal
    //!                     that terminated it (e.g. -9). Unchanged unless OP_OK is returned.
    //! \return OP_OK, NOT_OPENED when no command is started, OTHER_ERROR when the command could not be stopped
    //!         in bounded time: the command remains started and `close` may be called again
    Status close(I32& exit_status);

    //! \brief returns the raw shell handle
    //! \return raw shell handle
    ShellHandle* getHandle();

  private:
    T m_delegate;  //!< Delegate for the real implementation
};

template <typename T>
ShellUserInterface::Status ShellCommon<T>::start(const CHAR* command) {
    FW_ASSERT(command != nullptr);
    return this->m_delegate.start(command);
}

template <typename T>
ShellUserInterface::Status ShellCommon<T>::read(Stream stream, U8* buffer, FwSizeType& size, WaitType wait) {
    FW_ASSERT(buffer != nullptr);
    FW_ASSERT((stream == STDOUT) || (stream == STDERR), static_cast<FwAssertArgType>(stream));
    FW_ASSERT((wait == NO_WAIT) || (wait == WAIT), static_cast<FwAssertArgType>(wait));
    return this->m_delegate.read(stream, buffer, size, wait);
}

template <typename T>
ShellUserInterface::Status ShellCommon<T>::close(I32& exit_status) {
    return this->m_delegate.close(exit_status);
}

template <typename T>
ShellHandle* ShellCommon<T>::getHandle() {
    return this->m_delegate.getHandle();
}

}  // namespace Os

#endif
