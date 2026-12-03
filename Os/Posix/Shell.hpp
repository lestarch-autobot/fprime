// ======================================================================
// \title Os/Posix/Shell.hpp
// \brief posix implementation for Os::Shell, header and test definitions
// ======================================================================
#ifndef OS_POSIX_SHELL_HPP
#define OS_POSIX_SHELL_HPP

#include <Os/Interfaces/ShellInterface.hpp>

namespace Os {
namespace Posix {
namespace Shell {

//! \brief the command interpreter of the Posix Os::Shell implementation
//!
//! Every command runs as `/bin/sh -c <command>`: the interpreter that `system()` uses. This is the one place where
//! the interpreter is chosen. A project that needs another interpreter supplies its own Os::Shell implementation
//! and chooses it (CHOOSES_IMPLEMENTATIONS) instead of Os_Shell_Posix.
constexpr const CHAR* INTERPRETER_PATH = "/bin/sh";

//! ShellHandle class definition for posix implementations.
struct PosixShellHandle : public ShellHandle {
    static constexpr int INVALID = -1;  //!< Marks an unused process id or file descriptor

    int m_pid = INVALID;  //!< Interpreter process id, also its process group id
    int m_descriptors[ShellUserInterface::MAX_STREAM] = {INVALID,
                                                         INVALID};  //!< Read ends of the stdout and stderr pipes
    bool m_ended[ShellUserInterface::MAX_STREAM] = {false, false};  //!< Streams that have ended
};

//! \brief posix implementation of Os::ShellInterface
//!
//! One command is one `/bin/sh -c <command>` process (see INTERPRETER_PATH), started with fork/exec, with its
//! standard output and standard error on two pipes and its standard input on /dev/null. No function allocates
//! memory, and `popen` is not used.
//!
//! - The command inherits the environment and working directory of the caller, and no descriptor other than its
//!   standard input, output and error.
//! - The interpreter runs in its own process group. `close` sends SIGKILL to that group, whether or not the
//!   interpreter has exited, so everything the command started stops with it. Signals sent by a terminal to the
//!   caller's group (SIGINT, SIGHUP) do not reach the command.
//! - A helper that must outlive `close` has to leave the group and the streams:
//!   `setsid tool >/dev/null 2>&1 &`. `nohup tool &` alone is killed by `close`.
//! - A stream ends when all its writers closed it, or when the interpreter has exited and no unread byte remains.
//! - `close` reports exit status 127 when the interpreter or the command could not be executed.
class PosixShell : public ShellInterface {
  public:
    //! \brief time `close` waits for the killed interpreter to terminate before returning OTHER_ERROR
    static constexpr U32 CLOSE_TIMEOUT_MS = 1000;

    //! \brief constructor
    PosixShell() = default;

    //! \brief destructor
    //!
    //! Has the effect of `close` when a command is started. When that `close` fails, the descriptors are released
    //! and the process is abandoned: the destructor returns within CLOSE_TIMEOUT_MS in total.
    ~PosixShell() override;

    //! \brief start `/bin/sh -c <command>`
    //! \param command: NUL-terminated command string
    //! \return OP_OK, INVALID_STATE when a command is already started, NO_MORE_RESOURCES when the pipes or the
    //!         process could not be created because of a resource limit, OTHER_ERROR otherwise
    Status start(const CHAR* command) override;

    //! \brief read output of the started command into a caller-supplied buffer
    //! \param stream: stream to read
    //! \param buffer: destination of the output
    //! \param size: (in) capacity of buffer, (out) bytes copied
    //! \param wait: WAIT or NO_WAIT
    //! \return OP_OK (size 0: stream ended), WOULD_BLOCK, NOT_OPENED, INVALID_ARGUMENT, OTHER_ERROR
    Status read(Stream stream, U8* buffer, FwSizeType& size, WaitType wait) override;

    //! \brief kill the process group of the command, reap the interpreter and report its exit status
    //! \param exit_status: (out) exit status (0-255) or negative signal number
    //! \return OP_OK, NOT_OPENED, OTHER_ERROR when the interpreter did not terminate within CLOSE_TIMEOUT_MS
    Status close(I32& exit_status) override;

    //! \brief returns the raw shell handle
    //! \return raw shell handle
    ShellHandle* getHandle() override;

  private:
    //! \brief close the pipe descriptors held by the handle
    void releaseDescriptors();

    PosixShellHandle m_handle;  //!< Handle for PosixShell
};

}  // namespace Shell
}  // namespace Posix
}  // namespace Os

#endif  // OS_POSIX_SHELL_HPP
